#include "query_handler.h"

void* servidor_query()
{
    int socket_servidor = iniciar_servidor(config_master.puerto_query);

    while (true)
    {
        int socket_query = esperar_cliente(socket_servidor);

        if (socket_query != -1)
        {
            int *socket_ptr = malloc(sizeof(int));
            *socket_ptr = socket_query;

            pthread_t hilo_handler;

            pthread_create(&hilo_handler, NULL, (void *)handle_query, (void *)socket_ptr);
            pthread_detach(hilo_handler);
        }
    }

    return NULL;
}

void* handle_query(void* arg)
{
    int *socket_ptr = (int *)arg;
    int socket_query = *socket_ptr;
    free(socket_ptr);





    return NULL;
}