#include "planificador.h"

void iniciar_planificador()
{
    pthread_t hilo_planificador;
    int res;

    if (strcmp(config_master.algoritmo_planificacion, "FIFO") == 0)
        res = pthread_create(&hilo_planificador, NULL, planificador_fifo, NULL);
    
    else if (strcmp(config_master.algoritmo_planificacion, "PRIORIDADES") == 0)
        res = pthread_create(&hilo_planificador, NULL, planificador_prioridades, NULL);
    
    else
    {
        log_error(logger, "Algoritmo de planificación no reconocido.");
        exit(EXIT_FAILURE);
    }

    if (res != 0)
    {
        log_error(logger, "Se produjo un error al iniciar el planificador.");
        exit(EXIT_FAILURE);
    }

    pthread_detach(hilo_planificador);

    log_info(logger, "Planificador iniciado correctamente con algoritmo: %s",
        config_master.algoritmo_planificacion);
}

void* planificador_fifo()
{
    while (true)
    {
        pthread_mutex_lock(&mutex_ready);
        bool lista_ready_vacia = list_is_empty(lista_ready);
        pthread_mutex_unlock(&mutex_ready);

        if (!lista_ready_vacia)
        {
            pthread_mutex_lock(&mutex_ready);
            Query* query = list_get(lista_ready, 0);
            pthread_mutex_unlock(&mutex_ready);

            if (!query)
                continue;
            
            if (!esta_conectado(query->socket))
                gestionar_desconexion_query(query, false);

            pthread_mutex_lock(&mutex_workers);
            Worker* worker_libre = buscar_worker_libre();
            pthread_mutex_unlock(&mutex_workers);

            if (!worker_libre)
            {
                log_info(logger, "[DEBUG] No hay Workers libres.");
                sleep(1);
                continue;
            }
                

            if (!esta_conectado(worker_libre->socket))
                gestionar_desconexion_worker(worker_libre);

            worker_libre->ocupado = true;
            worker_libre->query_asociada = query;

            Ejecucion* ejecucion = malloc(sizeof(Ejecucion));
            ejecucion->worker = worker_libre;
            ejecucion->query = query;

            pthread_t hilo_ejecutor;
            int res = pthread_create(&hilo_ejecutor, NULL, gestionar_ejecucion, (void*)ejecucion);
            
            if (res != 0)
                log_error(logger, "Bro?");
            
            pthread_detach(hilo_ejecutor);
        }
        else
        {
            log_info(logger, "[DEBUG] No hay nadie en READY");
            sleep(1);
        }
    }

    return NULL;
}

void* planificador_prioridades()
{
    return NULL;
}

Worker* buscar_worker_libre()
{
    int cant_workers = list_size(lista_workers);

    Worker* worker_actual;

    for (int i = 0; i < cant_workers; i++)
    {
        worker_actual = list_get(lista_workers, i);

        if (!worker_actual->ocupado)
            return worker_actual;   
    }

    return NULL;
}

void* gestionar_ejecucion(void* arg)
{
    Ejecucion* ejecucion = (Ejecucion*) arg;
    Worker* worker = ejecucion->worker;
    Query* query = ejecucion->query;

    t_paquete* paquetex = crear_paquete();

    agregar_a_paquete(paquetex, query->path, strlen(query->path) + 1);
    agregar_a_paquete(paquetex, &(query->qid), sizeof(uint32_t));
    agregar_a_paquete(paquetex, &(query->qid), sizeof(uint32_t));

    enviar_paquete(paquetex, worker->socket);
    eliminar_paquete(paquetex);

    query->estado = EXEC;
    query->tiempo_espera = 0;
    
    pthread_mutex_lock(&mutex_exec);
    list_add(lista_exec, query);
    pthread_mutex_unlock(&mutex_exec);

    log_info(logger, "## Se envía la Query %u al Worker %u", query->qid, worker->id);

    bool hay_que_finalizar = false;
    t_paquete* paquete;

    while (!hay_que_finalizar)
    {
        int mensaje_worker = recibir_operacion(worker->socket);

        switch (mensaje_worker)
        {
            case FINALIZACION_QUERY:

            hay_que_finalizar = true;

            char* motivo = "Fin de instrucciones";

            paquete = crear_paquete();
            paquete->codigo_operacion = FINALIZACION;
            agregar_a_paquete(paquete, motivo, strlen(motivo) + 1);
            enviar_paquete(paquete, query->socket);
            eliminar_paquete(paquete);

            pthread_mutex_lock(&mutex_exec);
            int cant_exec = list_size(lista_exec);
            pthread_mutex_unlock(&mutex_exec);

            bool encontrado = false;

            for (int i = 0; i < cant_exec && !encontrado; i++)
            {
                if (query == list_get(lista_exec, i))
                {
                    encontrado = true;
                    pthread_mutex_lock(&mutex_exec);
                    list_remove(lista_exec, i);
                    pthread_mutex_unlock(&mutex_exec);
                }
            }

            query->estado = EXIT;
    
            sem_post(&grado_multiprogramacion);

            log_info(logger, "## Se terminó la Query %u en el Worker %u", query->qid, worker->id);

            liberar_query(query);

            break;

            case LECTURA_QUERY:

            t_list* worker_data = recibir_paquete(worker->socket);

            if (!worker_data)
            {
                log_error(logger, "Paquete vacio por parte de Worker");
                break;
            }
            if (!esta_conectado(query->socket))
            {
                gestionar_desconexion_query(query, true);
                worker->ocupado = false;
                worker->query_asociada = NULL;
                
                return NULL;
            }

            char* lectura = strdup(list_get(worker_data, 0));
            list_destroy_and_destroy_elements(worker_data, free);

            paquete = crear_paquete();
            paquete->codigo_operacion = LECTURA_ARCHIVO;
            agregar_a_paquete(paquete, lectura, strlen(lectura) + 1);
            enviar_paquete(paquete, query->socket);
            eliminar_paquete(paquete);

            log_info(logger,
                "## Se envía un mensaje de lectura de la Query %u en el Worker %u al Query Control",
                query->qid, worker->id);

            break;

            case -1:

            gestionar_desconexion_worker(worker);
            hay_que_finalizar = true;

            break;

            default:

            log_error(logger, "Mensaje desconocido recibido por parte de Worker: %d", mensaje_worker);

            break;
        }
    }

    return NULL;
}

void gestionar_desconexion_worker(Worker* worker)
{
    pthread_mutex_lock(&mutex_workers);
    int cant_workers = list_size(lista_workers);
    pthread_mutex_unlock(&mutex_workers);

    bool encontrado = false;

    for (int i = 0; i < cant_workers && !encontrado; i++)
    {
        if (worker == list_get(lista_workers, i))
        {
            pthread_mutex_lock(&mutex_workers);
            list_remove(lista_workers, i);
            pthread_mutex_unlock(&mutex_workers);

            encontrado = true;
        }
    }

    if (!encontrado)
    {
        log_warning(logger, "da");
        return;
    }

    // encontrado = false;

    if (worker->ocupado)
    {
        // Query* query_a_sacar;

        // pthread_mutex_lock(&mutex_exec);
        // int cant_exec = list_size(lista_exec);
        // pthread_mutex_unlock(&mutex_exec);

        // for (int i = 0; i < cant_exec && !encontrado; i++)
        // {
        //     if (worker->query_asociada == list_get(lista_exec, i))
        //     {
        //         query_a_sacar = list_remove(lista_exec, i);
        //         encontrado = true;
        //     }
        // }

        // if (!encontrado)
        // {
        //     log_error(logger, "qqqq");
        //     return;
        // }

        log_error(logger,
            "## Se desconecta el Worker %u - Se finaliza la Query %u - Cantidad total de Workers: %d",
            worker->id, worker->query_asociada->qid, list_size(lista_workers));
        
        gestionar_desconexion_query(worker->query_asociada, true);

        // pthread_mutex_lock(&mutex_ready);
        // list_add(lista_ready, query_a_sacar);
        // pthread_mutex_unlock(&mutex_ready);
    }
    else
        log_error(logger,
        "## Se desconecta el Worker %u - Se finaliza la Query NULL - Cantidad total de Workers: %d",
        worker->id, list_size(lista_workers));
    
    liberar_worker(worker);
}

void gestionar_desconexion_query(Query* query, bool estaba_en_worker)
{
    if (estaba_en_worker)
    {
        char* motivo = "Desconexión Worker";

        t_paquete* paquete = crear_paquete();
        paquete->codigo_operacion = FINALIZACION;
        agregar_a_paquete(paquete, motivo, strlen(motivo) + 1);
        enviar_paquete(paquete, query->socket);
        eliminar_paquete(paquete);
    }

    bool encontrado = false;

    pthread_mutex_lock(&mutex_ready);
    int cant_ready = list_size(lista_ready);
    pthread_mutex_unlock(&mutex_ready);

    for (int i = 0; i < cant_ready && !encontrado; i++)
    {
        if (query == list_get(lista_ready, i))
        {
            pthread_mutex_lock(&mutex_ready);
            list_remove(lista_ready, i);
            pthread_mutex_unlock(&mutex_ready);

            encontrado = true;
        }
    }

    pthread_mutex_lock(&mutex_exec);
    int cant_exec = list_size(lista_exec);
    pthread_mutex_unlock(&mutex_exec);

    for (int i = 0; i < cant_exec && !encontrado; i++)
    {
        if (query == list_get(lista_exec, i))
        {
            pthread_mutex_lock(&mutex_exec);
            list_remove(lista_exec, i);
            pthread_mutex_unlock(&mutex_exec);

            encontrado = true;
        }
    }

    if (!encontrado)
    {
        log_warning(logger, "Como que no se encontró");
        return;
    }
        

    query->estado = EXIT;
    
    sem_post(&grado_multiprogramacion);
    int grado;
    sem_getvalue(&grado_multiprogramacion, &grado);

    log_error(logger,
        "## Se desconecta un Query Control. Se finaliza la Query %u con prioridad %u. Nivel multiprogramación %d",
        query->qid, query->prioridad, grado);

    liberar_query(query);
}

void liberar_query(Query* query)
{
    free(query->path);
    temporal_destroy(query->tiempo_espera);
    free(query);
}

void liberar_worker(Worker* worker)
{
    liberar_query(worker->query_asociada);
    free(worker);
}