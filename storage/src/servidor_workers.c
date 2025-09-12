#include "servidor_workers.h"

static void enviar_tam_bloque(int worker_socket)
{
    t_paquete *paquete = crear_paquete();
    paquete->codigo_operacion = TAM_BLOQUE;
    agregar_a_paquete(paquete, &super_block.block_size, sizeof(int));
    enviar_paquete(paquete, worker_socket);
    eliminar_paquete(paquete);
}

static void *handle_conexion_worker(void *arg)
{
    int *socket_ptr = (int *)arg;
    int socket_worker_cliente = *socket_ptr;
    free(socket_ptr);

    int id_worker = -1;
    int cod_op = recibir_operacion(socket_worker_cliente);

    if (cod_op == HANDSHAKE_WORKER_STORAGE)
    {
        t_list *datos = recibir_paquete(socket_worker_cliente);
        if (list_size(datos) > 0)
        {
            int *id_ptr = (int *)list_get(datos, 0);
            id_worker = *id_ptr;
        }
        list_destroy_and_destroy_elements(datos, free);

        enviar_tam_bloque(socket_worker_cliente);
    }

    if (id_worker == -1)
    {
        log_error(logger, "No se pudo recibir el ID del worker en el handshake. Socket: %d", socket_worker_cliente);
        liberar_conexion(socket_worker_cliente);
        return NULL;
    }

    pthread_mutex_lock(&mutex_workers);
    Worker *worker = buscar_o_crear_worker(id_worker, socket_worker_cliente);
    pthread_mutex_unlock(&mutex_workers);

    log_info(logger, "Worker [%d] conectado.", id_worker);

    handle_operaciones_worker(worker);

    return NULL;
}

static void *servidor_workers(void *args)
{
    char *puerto = strdup(config_storage.puerto_escucha);
    log_info(logger, "Iniciando el servidor de Workers en el puerto %s...", puerto);
    int socket_servidor = iniciar_servidor(puerto);

    while (1)
    {
        int socket_cliente = esperar_cliente(socket_servidor);
        if (socket_cliente != -1)
        {

            pthread_t hilo_handler;
            int *socket_ptr = malloc(sizeof(int));
            *socket_ptr = socket_cliente;

            pthread_create(&hilo_handler, NULL, (void *)handle_conexion_worker, (void *)socket_ptr);
            pthread_detach(hilo_handler);
        }
        else
        {
            log_error(logger, "Error al aceptar nueva conexión de un Worker.");
        }
    }

    return NULL;
}

static Worker *buscar_o_crear_worker(int id, int socket)
{
    for (int i = 0; i < list_size(lista_workers); i++)
    {
        Worker *worker = (Worker *)list_get(lista_workers, i);
        if (worker->id == id)
        {
            return worker;
        }
    }

    Worker *nuevo_worker = malloc(sizeof(Worker));
    nuevo_worker->id = id;
    nuevo_worker->socket = socket;
    list_add(lista_workers, nuevo_worker);
    return nuevo_worker;
}

static void handle_operaciones_worker(Worker *worker)
{
    while (1)
    {
        int cod_op_worker = recibir_operacion(worker->socket);

        switch (cod_op_worker)
        {
        case HANDSHAKE_WORKER_STORAGE:
        {
            t_list *paquete = recibir_paquete(worker->socket);
            // Manejar el paquete recibido del worker. Responder con BLOCK_SIZE y BLOCK_COUNT
            list_destroy_and_destroy_elements(paquete, free);
            break;
        }
        case CREATE:
        case TRUNCATE:
        case WRITE:
        case READ:
        case TAG:
        case COMMIT:
        case FLUSH:
        case DELETE:
            // Aca se manejarían las operaciones específicas del worker
            log_info(logger, "Operación %d recibida del worker '%d'", cod_op_worker, worker->id);
        case ERROR:
        case -1:
        {
            log_error(logger, "Se desconectó el worker '%d' (Socket: %d).", worker->id, worker->socket);

            pthread_mutex_lock(&mutex_workers);
            for (int i = 0; i < list_size(lista_workers); i++)
            {
                Worker *w = (Worker *)list_get(lista_workers, i);
                if (w->socket == worker->socket && w->id == worker->id)
                {
                    list_remove(lista_workers, i);
                    free(w);
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_workers);

            liberar_conexion(worker->socket);
            return;
        }
        default:
            log_warning(logger, "Operación desconocida (%d) recibida del worker '%d'", cod_op_worker, worker->id);
            break;
        }
    }
}

void lanzar_servidor_workers()
{
    pthread_t hilo_servidor_workers;
    pthread_create(&hilo_servidor_workers, NULL, (void *)servidor_workers, NULL);
    pthread_detach(hilo_servidor_workers);
}