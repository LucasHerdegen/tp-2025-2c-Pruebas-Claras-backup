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

    if (strcmp(config_master.algoritmo_planificacion, "PRIORIDADES") == 0 && config_master.tiempo_aging > 0)
    {
        pthread_t hilo_aging;
        res = pthread_create(&hilo_aging, NULL, aging_monitor, NULL);

        if (res != 0)
        {
            log_error(logger, "Se produjo un error al iniciar el monitor de Aging.");
            exit(EXIT_FAILURE);
        }

        pthread_detach(hilo_aging);

        log_info(logger, "Hilo Aging iniciado correctamente!");
    }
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

            pthread_mutex_lock(&mutex_workers);
            Worker* worker_libre = buscar_worker_libre();
            pthread_mutex_unlock(&mutex_workers);

            if (!worker_libre)
            {
                log_info(logger, "[DEBUG] No hay Workers libres.");
                sleep(3);
                continue;
            } 

            pthread_mutex_lock(&mutex_ready);
            list_remove(lista_ready, 0);
            pthread_mutex_unlock(&mutex_ready);

            worker_libre->ocupado = true;
            worker_libre->query_asociada = query;

            Ejecucion* ejecucion = malloc(sizeof(Ejecucion));
            ejecucion->worker = worker_libre;
            ejecucion->query = query;

            pthread_t hilo_ejecutor;
            int res = pthread_create(&hilo_ejecutor, NULL, gestionar_ejecucion, (void*)ejecucion);
            
            if (res != 0)
            {
                log_error(logger, "Bro?");
                exit(EXIT_FAILURE);     
            }
            
            pthread_detach(hilo_ejecutor);
        }
        else
        {
            log_info(logger, "[DEBUG] No hay nadie en READY");
            sleep(3);
        }
    }

    return NULL;
}

void* planificador_prioridades()
{
    while (true)
    {
        pthread_mutex_lock(&mutex_ready);
        bool lista_ready_vacia = list_is_empty(lista_ready);
        pthread_mutex_unlock(&mutex_ready);

        if (!lista_ready_vacia)
        {
            pthread_mutex_lock(&mutex_ready);
            Query* query = seleccionar_query_prioridades();
            pthread_mutex_unlock(&mutex_ready);

            if (!query)
                continue;
            
            pthread_mutex_lock(&mutex_workers);
            Worker* worker_libre = buscar_worker_libre();
            pthread_mutex_unlock(&mutex_workers);

            if (!worker_libre)
            {
                Query* actual = NULL;
                bool desalojado = false;

                pthread_mutex_lock(&mutex_exec);
                for (int i = 0; i < list_size(lista_exec) && !desalojado; i++)
                {
                    actual = list_get(lista_exec, i);
                    if (query->prioridad < actual->prioridad)
                    {
                        pthread_mutex_lock(&mutex_workers);
                        worker_libre = buscar_worker_por_query(actual);
                        pthread_mutex_unlock(&mutex_workers);

                        if (!worker_libre)
                            log_error(logger, "What da hell o ma ga yei yei yei");
                        
                        t_paquete* paquete = crear_paquete();
                        paquete->codigo_operacion = DESALOJO_QUERY;
                        agregar_a_paquete(paquete, &(actual->qid), sizeof(uint32_t));
                        enviar_paquete(paquete, worker_libre->socket_interrupt);
                        eliminar_paquete(paquete);

                        desocupar_worker(worker_libre);

                        desalojado = true;
                    }
                }
                pthread_mutex_unlock(&mutex_exec);

                if (!desalojado)
                    continue;
            }

            int idx = -1;
            buscar_query_por_qid(query->qid, &idx);

            if (idx < 0)
            {
                log_error(logger, "A punto de cagarte la vida...");
                continue;
            }

            pthread_mutex_lock(&mutex_ready);
            list_remove(lista_ready, idx);
            pthread_mutex_unlock(&mutex_ready);

            worker_libre->ocupado = true;
            worker_libre->query_asociada = query;

            Ejecucion* ejecucion = malloc(sizeof(Ejecucion));
            ejecucion->worker = worker_libre;
            ejecucion->query = query;

            pthread_t hilo_ejecutor;
            int res = pthread_create(&hilo_ejecutor, NULL, gestionar_ejecucion, (void*)ejecucion);
            
            if (res != 0)
            {
                log_error(logger, "Bro?");
                exit(EXIT_FAILURE);     
            }
            
            pthread_detach(hilo_ejecutor);
        }
        else
        {
            log_info(logger, "[DEBUG] No hay nadie en READY");
            sleep(3);
        }
    }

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
    Ejecucion* ejecucion = (Ejecucion*)arg;
    Worker* worker = ejecucion->worker;
    Query* query = ejecucion->query;
    int res;

    t_paquete* paquete_q = crear_paquete();

    paquete_q->codigo_operacion = EJECUCION;
    agregar_a_paquete(paquete_q, &(query->pc), sizeof(uint32_t));

    res = enviar_paquete(paquete_q, query->socket_escucha);
    eliminar_paquete(paquete_q);

    if (res < 0)
    {
        gestionar_desconexion_query(query, false);
        desocupar_worker(worker);
        
        return NULL;
    }

    t_paquete* paquetex = crear_paquete();

    paquetex->codigo_operacion = EJECUCION_QUERY;
    agregar_a_paquete(paquetex, query->path, strlen(query->path) + 1);
    agregar_a_paquete(paquetex, &(query->qid), sizeof(uint32_t));
    agregar_a_paquete(paquetex, &(query->pc), sizeof(uint32_t));

    res = enviar_paquete(paquetex, worker->socket_escucha);
    eliminar_paquete(paquetex);

    if (res < 0)
    {
        gestionar_desconexion_worker(worker);

        return NULL;
    }

    query->estado = EXEC;
    temporal_destroy(query->tiempo_espera);
    
    pthread_mutex_lock(&mutex_exec);
    list_add(lista_exec, query);
    pthread_mutex_unlock(&mutex_exec);

    log_info(logger, "## Se envía la Query %u al Worker %u", query->qid, worker->id);

    bool hay_que_finalizar = false;
    t_paquete* paquete = NULL;
    t_list* worker_data = NULL;

    while (!hay_que_finalizar)
    {
        int mensaje_worker = recibir_operacion(worker->socket_escucha);

        switch (mensaje_worker)
        {
            case FINALIZACION_QUERY:

            hay_que_finalizar = true;

            worker_data = recibir_paquete(worker->socket_escucha);
            list_destroy_and_destroy_elements(worker_data, free);
            

            char* motivo = "Fin de instrucciones";

            paquete = crear_paquete();
            paquete->codigo_operacion = FINALIZACION;
            agregar_a_paquete(paquete, motivo, strlen(motivo) + 1);
            res = enviar_paquete(paquete, query->socket_escucha);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                gestionar_desconexion_query(query, false);
                desocupar_worker(worker);

                return NULL;
            }

            desocupar_worker(worker);

            pthread_mutex_lock(&mutex_exec);
            
            bool encontrado = false;
            Query* actual = NULL;

            for (int i = 0; i < list_size(lista_exec) && !encontrado; i++)
            {
                actual = list_get(lista_exec, i);

                if (query->qid == actual->qid)
                {
                    encontrado = true;
                    list_remove(lista_exec, i);
                }
            }

            pthread_mutex_unlock(&mutex_exec);

            if (!encontrado)
                log_error(logger, "????");

            query->estado = EXIT;

            log_info(logger, "## Se terminó la Query %u en el Worker %u", query->qid, worker->id);

            break;

            case LECTURA_QUERY:

            worker_data = recibir_paquete(worker->socket_escucha);

            if (!worker_data)
            {
                log_error(logger, "Paquete vacio por parte de Worker");
                break;
            }

            char* file = strdup((char*)list_get(worker_data, 0));
            char* tag = strdup((char*)list_get(worker_data, 1));
            char* lectura = strdup((char*)list_get(worker_data, 2));
            list_destroy_and_destroy_elements(worker_data, free);

            paquete = crear_paquete();
            paquete->codigo_operacion = LECTURA_ARCHIVO;
            agregar_a_paquete(paquete, file, strlen(file) + 1);
            agregar_a_paquete(paquete, tag, strlen(tag) + 1);
            agregar_a_paquete(paquete, lectura, strlen(lectura) + 1);

            res = enviar_paquete(paquete, query->socket_escucha);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                gestionar_desconexion_query(query, false);
                desocupar_worker(worker);

                return NULL;
            }

            log_info(logger,
                "## Se envía un mensaje de lectura de la Query %u en el Worker %u al Query Control",
                query->qid, worker->id);

            break;

            case DESALOJO_QUERY:

            hay_que_finalizar = true;

            worker_data = recibir_paquete(worker->socket_escucha);
            uint32_t pc_nuevo = *(uint32_t*)list_get(worker_data, 0);
            
            paquete = crear_paquete();
            paquete->codigo_operacion = DESALOJO;
            agregar_a_paquete(paquete, &pc_nuevo, sizeof(uint32_t));

            res = enviar_paquete(paquete, query->socket_escucha);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                gestionar_desconexion_query(query, false);
                desocupar_worker(worker);
            }

            desocupar_worker(worker);

            pthread_mutex_lock(&mutex_exec);
            
            bool encontrado_2 = false;
            Query* actual_2 = NULL;

            for (int i = 0; i < list_size(lista_exec) && !encontrado_2; i++)
            {
                actual_2 = list_get(lista_exec, i);

                if (query->qid == actual_2->qid)
                {
                    encontrado_2 = true;
                    list_remove(lista_exec, i);
                }
            }

            pthread_mutex_unlock(&mutex_exec);

            if (!encontrado_2)
                log_error(logger, "????");

            query->estado = READY;
            query->pc = pc_nuevo;
            query->tiempo_espera = temporal_create();

            pthread_mutex_lock(&mutex_ready);
            list_add(lista_ready, query);
            pthread_mutex_unlock(&mutex_ready);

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

    bool encontrado = false;
    Worker* actual = NULL;

    for (int i = 0; i < list_size(lista_workers) && !encontrado; i++)
    {
        actual = list_get(lista_workers, i);

        if (worker->id == actual->id)
        {
            list_remove(lista_workers, i);
            encontrado = true;
        }
    }

    pthread_mutex_unlock(&mutex_workers);

    if (!encontrado)
    {
        log_warning(logger, "da");
        return;
    }

    if (worker->ocupado)
    {
        log_error(logger,
            "## Se desconecta el Worker %u - Se finaliza la Query %u - Cantidad total de Workers: %d",
            worker->id, worker->query_asociada->qid, list_size(lista_workers));
        
        gestionar_desconexion_query(worker->query_asociada, true);
        liberar_query(worker->query_asociada);
    }
    else
        log_error(logger,
        "## Se desconecta el Worker %u - Se finaliza la Query NULL - Cantidad total de Workers: %d",
        worker->id, list_size(lista_workers));
    
    liberar_worker(worker);
}

void gestionar_desconexion_query(Query* query, bool notifico_a_query)
{
    if (!query)
        return;

    if (!__sync_bool_compare_and_swap(&query->liberado, false, true)) 
        return;

    bool encontrado = false;
    
    pthread_mutex_lock(&mutex_workers);

    Worker* worker_actual = NULL;

    for (int i = 0; i < list_size(lista_workers) && !encontrado; i++)
    {
        worker_actual = list_get(lista_workers, i);

        if (query->qid == worker_actual->query_asociada->qid)
        {
            encontrado = true;

            t_paquete* paquete = crear_paquete();
            paquete->codigo_operacion = DESALOJO_QUERY;
            agregar_a_paquete(paquete, &(query->qid), sizeof(uint32_t));
            enviar_paquete(paquete, worker_actual->socket_interrupt);
            eliminar_paquete(paquete);

            desocupar_worker(worker_actual);
            // worker_actual->ocupado = false;
        }
    }

    pthread_mutex_unlock(&mutex_workers);

    if (notifico_a_query)
    {
        char* motivo = "Desconexión Worker";

        t_paquete* paquete = crear_paquete();
        paquete->codigo_operacion = FINALIZACION;
        agregar_a_paquete(paquete, motivo, strlen(motivo) + 1);
        enviar_paquete(paquete, query->socket_escucha);
        eliminar_paquete(paquete);
    }

    encontrado = false;
    Query* actual = NULL;

    pthread_mutex_lock(&mutex_ready);

    for (int i = 0; i < list_size(lista_ready) && !encontrado; i++)
    {
        actual = list_get(lista_ready, i);
        if (query->qid == actual->qid)
        {
            list_remove(lista_ready, i);
            encontrado = true;
        }
    }

    pthread_mutex_unlock(&mutex_ready);

    pthread_mutex_lock(&mutex_exec);

    for (int i = 0; i < list_size(lista_exec) && !encontrado; i++)
    {
        actual = list_get(lista_exec, i);

        if (query->qid == actual->qid)
        {
            list_remove(lista_exec, i);
            encontrado = true;
        }
    }

    pthread_mutex_unlock(&mutex_exec);

    if (!encontrado)
    {
        log_warning(logger, "Como que no se encontró");
        return;
    }

    query->estado = EXIT;

    log_error(logger,
        "## Se desconecta un Query Control. Se finaliza la Query %u con prioridad %u.",
        query->qid, query->prioridad);

    // liberar_query(query);
}

void liberar_query(Query* query)
{
    if (!query)
        return;
        
    if (query->path)
    {
        free(query->path);
        query->path = NULL;
    }

    if (query->tiempo_espera->status == TEMPORAL_STATUS_RUNNING)
        temporal_destroy(query->tiempo_espera);

    free(query);
}

void liberar_worker(Worker* worker)
{
    worker->query_asociada = NULL;
    free(worker);
}

void desocupar_worker(Worker* worker)
{
    worker->ocupado = false;
    // worker->query_asociada = NULL;
}

void avisar_desconexion_query(int socket_query)
{
    char* motivo = "Desconexión Worker";

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = FINALIZACION;
    agregar_a_paquete(paquete, motivo, strlen(motivo) + 1);
    enviar_paquete(paquete, socket_query);
    eliminar_paquete(paquete);
}

Query* seleccionar_query_prioridades()
{
    return list_get_minimum(lista_ready, comparador_prioridades);
}

void* comparador_prioridades(void* a, void* b)
{
    Query* query_1 = (Query*) a;
    Query* query_2 = (Query*) b;
    return query_1->prioridad < query_2->prioridad ? query_1 : query_2;
}

Worker* buscar_worker_por_query(Query* query)
{
    Worker* actual = NULL;

    for (int i = 0; i < list_size(lista_workers); i++)
    {
        actual = list_get(lista_workers, i);

        if (query->qid == actual->query_asociada->qid)
            return actual;
    }

    return NULL;
}

void* aging_monitor(void*)
{
    Query* query = NULL;

    while (true)
    {
        pthread_mutex_lock(&mutex_ready);

        for (int i = 0; i < list_size(lista_ready); i++)
        {
            query = list_get(lista_ready, i);

            if (query->tiempo_espera->status == TEMPORAL_STATUS_RUNNING &&
                temporal_gettime(query->tiempo_espera) > config_master.tiempo_aging &&
                query->prioridad > 0)
            {
                query->prioridad--;
                temporal_destroy(query->tiempo_espera);
                query->tiempo_espera = temporal_create();
            }
        }

        pthread_mutex_unlock(&mutex_ready);
    }

    return NULL;
}