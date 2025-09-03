#include "query_handler.h"

void* servidor_query()
{
    int socket_servidor = iniciar_servidor(config_master.puerto_query);

    while (true)
    {
        int socket_query = esperar_cliente(socket_servidor);

        if (socket_query != -1)
        registrar_query(socket_query);   
    }

    return NULL;
}

void registrar_query(int socket_query)
{
    Query* query = malloc(sizeof(Query));
    query->estado = READY;
    query->qid = qid_global++;
    query->socket = socket_query;
    query->tiempo_espera = temporal_create();

    pthread_mutex_lock(&mutex_ready);
    list_add(lista_ready, query);
    pthread_mutex_unlock(&mutex_ready);
}