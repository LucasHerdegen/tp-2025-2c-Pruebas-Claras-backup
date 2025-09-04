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
                gestionar_desconexion_query(query);

            pthread_mutex_lock(&mutex_workers);
            Worker* worker_libre = buscar_worker_libre();
            pthread_mutex_unlock(&mutex_workers);

            if (!worker_libre)
                continue;

            if (!esta_conectado(worker_libre->socket))
                gestionar_desconexion_worker(worker_libre);

            worker_libre->ocupado = true;

            Ejecucion* ejecucion = malloc(sizeof(Ejecucion));
            ejecucion->worker = worker_libre;
            ejecucion->query = query;

            pthread_t hilo_ejecutor;
            int res = pthread_create(&hilo_ejecutor, NULL, mandar_ejecucion, (void*)ejecucion);
            
            if (res != 0)
                log_error(logger, "Bro?");
            
            pthread_detach(hilo_ejecutor);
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

void* mandar_ejecucion(void* arg)
{
    Ejecucion* ejecucion = (Ejecucion*) arg;
    Worker* worker = ejecucion->worker;
    Query* query = ejecucion->query;

    t_paquete* paquete = crear_paquete();

    agregar_a_paquete(paquete, query->path, strlen(query->path));
    agregar_a_paquete(paquete, &(query->qid), sizeof(uint32_t));
    agregar_a_paquete(paquete, &(query->qid), sizeof(uint32_t));

    enviar_paquete(paquete, worker->socket);
    eliminar_paquete(paquete);

    query->estado = EXEC;
    query->tiempo_espera = 0;
    
    pthread_mutex_lock(&mutex_exec);
    list_add(lista_exec, query);
    pthread_mutex_unlock(&mutex_exec);





    return NULL;
}

void gestionar_desconexion_worker(Worker* worker)
{
    
}

void gestionar_desconexion_query(Query* query)
{

}