// #include "worker_handler.h"

// void iniciar_servidor_worker()
// {
//     pthread_t hilo;
//     int res = pthread_create(&hilo, NULL, servidor_worker, NULL);

//     if (res != 0)
//     {
//         log_error(logger, "Error al levantar servidor de Workers");
//         exit(EXIT_FAILURE);
//     }
    
//     pthread_detach(hilo);
// }

// void* servidor_worker()
// {
//     int socket_servidor = iniciar_servidor(config_master.puerto_worker);

//     while (true)
//     {
//         int socket_worker = esperar_cliente(socket_servidor);

//         if (socket_worker != -1)
//             registrar_worker(socket_worker);
//     }

//     return NULL;
// }

// void registrar_worker(int socket_worker)
// {
//     int codigo_operacion = recibir_operacion(socket_worker);

//     if (codigo_operacion != HANDSHAKE_MASTER_WORKER)
//         return;

//     t_list* worker_data = recibir_paquete(socket_worker);
//     uint32_t worker_id = *(uint32_t*)list_get(worker_data, 0);

//     list_destroy_and_destroy_elements(worker_data, free);

//     Worker* worker = malloc(sizeof(Worker));
//     worker->query_asociada = NULL;
//     worker->ocupado = false;
//     worker->socket = socket_worker;
//     worker->id = worker_id;

//     pthread_mutex_lock(&mutex_workers);
//     list_add(lista_workers, worker);
//     int cantidad_workers = list_size(lista_workers);
//     pthread_mutex_unlock(&mutex_workers);

//     log_info(logger, "## Se conecta el Worker %u - Cantidad total de Workers: %d", worker->id, cantidad_workers);
// }