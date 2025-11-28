#include "servidor.h"

void iniciar_servidor_qw()
{
    pthread_t hilo_servidor;
    int res = pthread_create(&hilo_servidor, NULL, servidor_qw, NULL);

    if (res != 0)
    {
        log_error(logger, "No se pudo iniciar el servidor... Terminando.");
        exit(EXIT_FAILURE);
    }

    pthread_detach(hilo_servidor);
}

void* servidor_qw(void*)
{
    int socket_servidor = iniciar_servidor(config_master.puerto_escucha);

    while (true)
    {
        int socket_cliente = esperar_cliente(socket_servidor);

        if (socket_cliente == -1)
            continue;

        int cod_op = recibir_operacion(socket_cliente);

        switch (cod_op)
        {
            case HANDSHAKE_MASTER_QUERY_ESCUCHA:
                registrar_query_escucha(socket_cliente);
                break;
            case HANDSHAKE_MASTER_QUERY_MONITOR:
                registrar_query_monitor(socket_cliente);
                break;
            case HANDSHAKE_MASTER_WORKER_ESCUCHA:
                registrar_worker_escucha(socket_cliente);
                break;
            case HANDSHAKE_MASTER_WORKER_INTERRUPT:
                registrar_worker_interrupt(socket_cliente);
                break;
            default:
                log_warning(logger, "Handshake desconocido");
                liberar_conexion(socket_cliente);
                break;

        }
    }

    return NULL;
}

void registrar_query_escucha(int socket_query)
{   
    t_list* query_data = recibir_paquete(socket_query);
    char* path = strdup((char*)list_get(query_data, 0));
    uint32_t prioridad = *(uint32_t*)list_get(query_data, 1);

    list_destroy_and_destroy_elements(query_data, free);

    Query* query = malloc(sizeof(Query));
    query->estado = NEW;
    query->qid = qid_global++;
    query->socket_escucha = socket_query;
    query->socket_monitor = -1;
    query->tiempo_espera = temporal_create();
    query->path = path;
    query->prioridad = prioridad;
    query->liberado = false;
    query->pc = 0;

    pthread_mutex_lock(&mutex_new);
    list_add(lista_new, query);
    pthread_mutex_unlock(&mutex_new);

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = HANDSHAKE_MASTER_QUERY_ESCUCHA;
    agregar_a_paquete(paquete, &query->qid, sizeof(uint32_t));
    int res = enviar_paquete(paquete, query->socket_escucha);
    eliminar_paquete(paquete);

    if (res < 0)
    {
        log_error(logger, "Se desconecta Query %u antes de asociarle el socket de monitoreo", query->qid);
        gestionar_desconexion_query(query->qid, false);
        return;
    }

    log_info(logger,
        "## Se conecta un Query Control para ejecutar la Query %s con prioridad %u - Id asignado: %u.",
        query->path,
        query->prioridad,
        query->qid
    );
}

void registrar_query_monitor(int socket_monitor)
{
    t_list* query_data = recibir_paquete(socket_monitor);
    uint32_t qid = *(uint32_t*)list_get(query_data, 0);

    Query* query = NULL;
    bool encontrado = false;

    pthread_mutex_lock(&mutex_new);

    for (int i = 0; i < list_size(lista_new) && !encontrado; i++)
    {
        Query* actual = list_get(lista_new, i);
        if (actual->qid == qid && actual->socket_monitor == -1)
        {
            query = list_remove(lista_new, i);
            encontrado = true;
        }
    }

    pthread_mutex_unlock(&mutex_new);

    if (!encontrado)
    {
        log_error(logger, "## No se encontró la Query en espera para el socket de monitoreo");
        liberar_conexion(socket_monitor);
        list_destroy_and_destroy_elements(query_data, free);
        return;
    }

    query->socket_monitor = socket_monitor;
    query->estado = READY;
    
    pthread_mutex_lock(&mutex_ready);
    list_add(lista_ready, query);
    pthread_mutex_unlock(&mutex_ready);

    log_info(logger, "## Query %u completada. Pasa a la cola READY.", query->qid);

    MonitorArg* marg = malloc(sizeof(MonitorArg));
    marg->socket_monitor = socket_monitor;
    marg->qid = query->qid;
    
    pthread_t thread_monitor;

    int res = pthread_create(&thread_monitor, NULL, monitorear_conexion_query, (void*)marg);
    if (res != 0)
    {
        log_error(logger, "Fallo al crear hilo monitor");
        exit(EXIT_FAILURE);
    }

    pthread_detach(thread_monitor); 

    list_destroy_and_destroy_elements(query_data, free);

    sem_post(&sem_cantidad_ready);
}

void* monitorear_conexion_query(void* arg)
{
    MonitorArg* marg = (MonitorArg*)arg;
    int sock = marg->socket_monitor;
    uint32_t qid = marg->qid;
    free(marg);

    char buffer;
    int r = recv(sock, &buffer, 1, MSG_PEEK);

    if (r <= 0)
    {
        log_info(logger, "## Desconexión detectada en socket de monitor para Query %u.", qid);

        Query* query = buscar_query_por_qid(qid, NULL);

        if (query)
            gestionar_desconexion_query(qid, false);
        
    }

    liberar_conexion(sock);
    return NULL;
}


void registrar_worker_escucha(int socket_worker)
{
    t_list* worker_data = recibir_paquete(socket_worker);
    uint32_t worker_id = *(uint32_t*)list_get(worker_data, 0);
    list_destroy_and_destroy_elements(worker_data, free);

    Worker* worker_existente = buscar_worker_por_id(worker_id);
    if (worker_existente)
    {
        log_warning(logger, "Reconexión detectada: Worker %u ya existía. Eliminando sesión anterior (Zombie).", worker_id);
        gestionar_desconexion_worker(worker_existente);
    }

    Worker* worker = malloc(sizeof(Worker));
    worker->query_asociada = NULL;
    worker->ocupado = false;
    worker->socket_escucha = socket_worker;
    worker->id = worker_id;
    sem_init(&worker->sem_sync_desalojo, 0,0);

    pthread_mutex_lock(&mutex_workers);
    list_add(lista_workers, worker);
    int cantidad = list_size(lista_workers);
    pthread_mutex_unlock(&mutex_workers);

    sem_post(&sem_cantidad_workers);

    log_info(logger,
        "## Se conecta el Worker %u via escucha - Cantidad total de Workers: %d", worker->id, cantidad);
}

void registrar_worker_interrupt(int socket_worker_interrupt)
{
    t_list* worker_data = recibir_paquete(socket_worker_interrupt);
    uint32_t worker_id = *(uint32_t*)list_get(worker_data, 0);

    Worker* worker = buscar_worker_por_id(worker_id);

    if (!worker)
    {
        log_error(logger, "No se encontró Worker para registrar su interrupt...");
        exit(EXIT_FAILURE);
    }

    worker->socket_interrupt = socket_worker_interrupt;

    pthread_mutex_lock(&mutex_workers);
    int cantidad = list_size(lista_workers);
    pthread_mutex_unlock(&mutex_workers);

    log_info(logger,
        "## Se conecta el Worker %u via interrupt - Cantidad total de Workers: %d", worker->id, cantidad);
}