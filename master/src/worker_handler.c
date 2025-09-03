#include "worker_handler.h"

void* servidor_worker()
{
    int socket_servidor = iniciar_servidor(config_master.puerto_worker);

    while (true)
    {
        int socket_worker = esperar_cliente(socket_servidor);

        if (socket_worker != 1)
        registrar_worker(socket_worker);
    }

    return NULL;
}

void registrar_worker(int socket_worker)
{
    int codigo_operacion = recibir_operacion(socket_worker);

    if (codigo_operacion != HANDSHAKE)
        return;

    t_list* worker_data = recibir_paquete(socket_worker);
    uint32_t worker_id = *(int*)list_get(worker_data, 0);

    Worker* worker = malloc(sizeof(Worker));
    worker->ocupado = false;
    worker->socket = socket_worker;
    worker->id = worker_id;
}