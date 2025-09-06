// #include "query_handler.h"

// void iniciar_servidor_query()
// {
//     pthread_t hilo_servidor;
//     int res = pthread_create(&hilo_servidor, NULL, servidor_query, NULL);

//     if (res != 0)
//     {
//         log_error(logger, "Error al levantar el servidor para Querys... Terminando programa.");
//         exit(EXIT_FAILURE);
//     }

//     pthread_detach(hilo_servidor);
// }

// void* servidor_query()
// {
//     int socket_servidor = iniciar_servidor(config_master.puerto_query);

//     while (true)
//     {
//         int socket_query = esperar_cliente(socket_servidor);

//         if (socket_query != -1)
//         registrar_query(socket_query);   
//     }

//     return NULL;
// }

// void registrar_query(int socket_query)
// {
//     int codigo_operacion = recibir_operacion(socket_query);

//     if (codigo_operacion != HANDSHAKE_MASTER_QUERY)
//         return;
    
//     t_list* query_data = recibir_paquete(socket_query);
//     char* path = strdup((char*)list_get(query_data, 0));
//     uint32_t prioridad = *(uint32_t*)list_get(query_data, 1);

//     list_destroy_and_destroy_elements(query_data, free);

//     Query* query = malloc(sizeof(Query));
//     query->estado = READY;
//     query->qid = qid_global++;
//     query->socket = socket_query;
//     query->tiempo_espera = temporal_create();
//     query->path = path;
//     query->prioridad = prioridad;

//     sem_wait(&grado_multiprogramacion);

//     pthread_mutex_lock(&mutex_ready);
//     list_add(lista_ready, query);
//     pthread_mutex_unlock(&mutex_ready);

//     int grado;
//     sem_getvalue(&grado_multiprogramacion, &grado);

//     log_info(logger,
//         "## Se conecta un Query Control para ejecutar la Query %s con prioridad %u - Id asignado: %u. Nivel multiprogramación %d",
//         query->path,
//         query->prioridad,
//         query->qid,
//         grado
//     );
// }
