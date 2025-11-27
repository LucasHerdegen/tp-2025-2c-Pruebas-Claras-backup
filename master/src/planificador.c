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

void* planificador_fifo(void*)
{
    while (true)
    {
        sem_wait(&sem_cantidad_ready);
        sem_wait(&sem_cantidad_workers);

        pthread_mutex_lock(&mutex_ready);

        if (list_is_empty(lista_ready))
        {
            pthread_mutex_unlock(&mutex_ready);
            sem_post(&sem_cantidad_workers);
            continue;
        }

        Query* query = list_remove(lista_ready, 0);

        pthread_mutex_unlock(&mutex_ready);

        pthread_mutex_lock(&mutex_workers);

        Worker* worker_libre = buscar_worker_libre();

        if (!worker_libre)
        {
            pthread_mutex_unlock(&mutex_workers);

            pthread_mutex_lock(&mutex_ready);
            list_add_in_index(lista_ready, 0, query);
            pthread_mutex_unlock(&mutex_ready);
            
            sem_post(&sem_cantidad_ready);

            continue;
        }

        worker_libre->ocupado = true;
        worker_libre->query_asociada = query;

        pthread_mutex_unlock(&mutex_workers);

        Ejecucion* ejecucion = malloc(sizeof(Ejecucion));
        ejecucion->worker = worker_libre;
        ejecucion->query = query;

        pthread_t hilo_ejecutor;
        pthread_create(&hilo_ejecutor, NULL, gestionar_ejecucion, (void*)ejecucion);
        pthread_detach(hilo_ejecutor);
    }

    return NULL;
}

void* planificador_prioridades(void*)
{
    while (true)
    {
        sem_wait(&sem_cantidad_ready);

        pthread_mutex_lock(&mutex_ready);

        if (list_is_empty(lista_ready))
        {
            pthread_mutex_unlock(&mutex_ready);
            continue;
        }

        Query* query = seleccionar_query_prioridades();
        
        bool encontrado = false;
        for (int i = 0; i < list_size(lista_ready); i++)
        {
            Query* aux = list_get(lista_ready, i);
            if (aux->qid == query->qid)
            {
                list_remove(lista_ready, i);
                encontrado = true;
                break;
            }
        }

        pthread_mutex_unlock(&mutex_ready);

        if (!encontrado) continue;

        Worker* target_worker = NULL;
        // bool es_desalojo = false;

        pthread_mutex_lock(&mutex_workers);
        target_worker = buscar_worker_libre();
        pthread_mutex_unlock(&mutex_workers);
        
        if (target_worker) { sem_trywait(&sem_cantidad_workers); }
        else
        {
            target_worker = buscar_victima_desalojo(query->prioridad);
            if (target_worker)
            {
                // es_desalojo = true;
                
                log_info(logger, "## Desalojando Worker %u (Prioridad %u) para ejecutar Query %u (Prioridad %u)", 
                         target_worker->id, target_worker->query_asociada->prioridad, query->qid, query->prioridad);

                t_paquete* paquete = crear_paquete();
                paquete->codigo_operacion = DESALOJO_QUERY;
                agregar_a_paquete(paquete, &(target_worker->query_asociada->qid), sizeof(uint32_t));
                enviar_paquete(paquete, target_worker->socket_interrupt);
                eliminar_paquete(paquete);

                sem_wait(&target_worker->sem_sync_desalojo);
            }
        }

        if (target_worker)
        {
            target_worker->ocupado = true;
            target_worker->query_asociada = query;

            Ejecucion* ejecucion = malloc(sizeof(Ejecucion));
            ejecucion->worker = target_worker;
            ejecucion->query = query;

            pthread_t hilo_ejecutor;
            pthread_create(&hilo_ejecutor, NULL, gestionar_ejecucion, (void*)ejecucion);
            pthread_detach(hilo_ejecutor);
        } 
        else
        {
            pthread_mutex_lock(&mutex_ready);
            list_add(lista_ready, query);
            pthread_mutex_unlock(&mutex_ready);

            sem_post(&sem_cantidad_ready);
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

    free(ejecucion);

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
    if (query->tiempo_espera) temporal_destroy(query->tiempo_espera);
    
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
                
                char* mensaje_recibido = (char*)list_get(worker_data, 0);
                char* motivo = strdup(mensaje_recibido); 
                
                list_destroy_and_destroy_elements(worker_data, free);

                paquete = crear_paquete();
                paquete->codigo_operacion = FINALIZACION;
                agregar_a_paquete(paquete, motivo, strlen(motivo) + 1);
                
                res = enviar_paquete(paquete, query->socket_escucha);
                eliminar_paquete(paquete);
                
                log_info(logger, "## Finalizando Query %u. Motivo: %s", query->qid, motivo);
                
                free(motivo);

                if (res < 0)
                {
                    gestionar_desconexion_query(query, false);
                    desocupar_worker(worker);
                    return NULL;
                }

                if (res < 0)
                {
                    gestionar_desconexion_query(query, false);
                    desocupar_worker(worker);
                    return NULL;
                }

                desocupar_worker(worker);

                pthread_mutex_lock(&mutex_exec);

                bool encontrado = false;
                for (int i = 0; i < list_size(lista_exec) && !encontrado; i++)
                {
                    Query* actual = list_get(lista_exec, i);
                    if (query->qid == actual->qid)
                    {
                        list_remove(lista_exec, i);
                        encontrado = true;
                    }
                }

                pthread_mutex_unlock(&mutex_exec);

                if (!encontrado)
                    log_error(logger, "No se encontró la query %u en EXEC al finalizar", query->qid);

                query->estado = EXIT;
                log_info(logger, "## Se terminó la Query %u en el Worker %u", query->qid, worker->id);
                break;

            case LECTURA_QUERY:
                worker_data = recibir_paquete(worker->socket_escucha);
                if (!worker_data)
                {
                    log_error(logger, "Paquete vacío por parte de Worker en lectura");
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
                free(file); free(tag); free(lectura);

                if (res < 0)
                {
                    gestionar_desconexion_query(query, false);
                    desocupar_worker(worker);
                    return NULL;
                }

                log_info(logger, "## Se envía un mensaje de lectura de la Query %u en el Worker %u al Query Control", query->qid, worker->id);
                break;

            case DESALOJO_QUERY:
                hay_que_finalizar = true;

                worker_data = recibir_paquete(worker->socket_escucha);
                uint32_t pc_nuevo = *(uint32_t*)list_get(worker_data, 0);
                char* motivo_finalizacion = strdup((char*)list_get(worker_data, 1));
                list_destroy_and_destroy_elements(worker_data, free);
                
                paquete = crear_paquete();
                paquete->codigo_operacion = DESALOJO;
                agregar_a_paquete(paquete, &pc_nuevo, sizeof(uint32_t));
                agregar_a_paquete(paquete, motivo_finalizacion, strlen(motivo_finalizacion) + 1);

                res = enviar_paquete(paquete, query->socket_escucha);
                eliminar_paquete(paquete);

                if (res < 0)
                {
                    gestionar_desconexion_query(query, false);
                    desocupar_worker(worker);
                    sem_post(&worker->sem_sync_desalojo);
                    return NULL;
                }

                worker->ocupado = false;
                sem_post(&worker->sem_sync_desalojo);

                pthread_mutex_lock(&mutex_exec);

                bool encontrado_desalojo = false;
                for (int i = 0; i < list_size(lista_exec) && !encontrado_desalojo; i++)
                {
                    Query* actual = list_get(lista_exec, i);
                    if (query->qid == actual->qid)
                    {
                        list_remove(lista_exec, i);
                        encontrado_desalojo = true;
                    }
                }

                pthread_mutex_unlock(&mutex_exec);

                if (!encontrado_desalojo)
                    log_error(logger, "No se encontró la query %u en EXEC al desalojar", query->qid);

                query->estado = READY;
                query->pc = pc_nuevo;
                query->tiempo_espera = temporal_create();

                pthread_mutex_lock(&mutex_ready);
                list_add(lista_ready, query);
                pthread_mutex_unlock(&mutex_ready);

                sem_post(&sem_cantidad_ready);

                log_info(logger, "## Se desalojó la Query %u del Worker %u - Vuelve a READY", query->qid, worker->id);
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
        sem_post(&worker->sem_sync_desalojo);
        gestionar_desconexion_query(worker->query_asociada, true);
    }
    else
    {
        if (sem_trywait(&sem_cantidad_workers) != 0) 
            log_warning(logger, "Error de consistencia en semáforo workers al desconectar");

        log_error(logger,
        "## Se desconecta el Worker %u - Se finaliza la Query NULL - Cantidad total de Workers: %d",
        worker->id, list_size(lista_workers));
    }
        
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

        if (worker_actual->query_asociada && query->qid == worker_actual->query_asociada->qid)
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

    liberar_query(query);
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
    sem_post(&sem_cantidad_workers);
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

static inline bool supero_tiempo_espera(Query* query)
{
    return query->tiempo_espera->status == TEMPORAL_STATUS_RUNNING &&
        temporal_gettime(query->tiempo_espera) > config_master.tiempo_aging &&
        query->prioridad > 0;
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

            if (supero_tiempo_espera(query))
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

Worker* buscar_victima_desalojo(uint32_t prioridad_query_nueva)
{
    Worker* worker_victima = NULL;
    Query* query_victima = NULL;
    
    // Buscamos la query con MAYOR número de prioridad (menos importante)
    // que sea estrictamente MAYOR que la nuestra.
    uint32_t peor_prioridad = prioridad_query_nueva; 

    pthread_mutex_lock(&mutex_exec);
    pthread_mutex_lock(&mutex_workers);

    for (int i = 0; i < list_size(lista_exec); i++)
    {
        Query* actual = list_get(lista_exec, i);
        
        if (actual->prioridad > peor_prioridad)
        {
            peor_prioridad = actual->prioridad;
            query_victima = actual;
        }
    }

    if (query_victima)
        worker_victima = buscar_worker_por_query(query_victima);
    
    pthread_mutex_unlock(&mutex_workers);
    pthread_mutex_unlock(&mutex_exec);

    return worker_victima;
}