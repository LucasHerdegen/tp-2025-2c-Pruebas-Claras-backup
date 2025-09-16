#include "servidor_workers.h"

static void enviar_tam_bloque(int worker_socket)
{
    t_paquete *paquete = crear_paquete();
    paquete->codigo_operacion = TAM_BLOQUE;
    agregar_a_paquete(paquete, &super_block.block_size, sizeof(uint32_t));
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

    log_info(logger, "## Se conecta el Worker [#%d] - Cantidad de Workers: [%d]", id_worker, list_size(lista_workers));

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
        case CREATE:
        {
            RespuestaOperacionFS response = manejar_operacion_fs(CREAR_FILE, "", "", -1, NULL, 0);
            if (response == OPERACION_OK)
            {
                log_info(logger, "## Query ID: [%d] - File Creado [%s:%s]", 0, "FILE", "TAG");
            }
            else
            {
                log_error(logger, "Error al crear archivo por el worker '%d': %d", worker->id, response);
            }
            break;
        }
        case TRUNCATE:
        {
            RespuestaOperacionFS response = manejar_operacion_fs(TRUNCAR_FILE, "", "", -1, NULL, 0);
            if (response == OPERACION_OK)
            {
                log_info(logger, "## Query ID: [%d] - File Truncado [%s:%s] - Tamaño: [%d]", 0, "FILE", "TAG", 0);
            }
            else
            {
                log_error(logger, "Error al truncar archivo por el worker '%d': %d", worker->id, response);
            }
            break;
        }
        case WRITE:
        {
            RespuestaOperacionFS response = manejar_operacion_fs(ESCRIBIR_BLOQUE, "", "", -1, NULL, 0);
            if (response == OPERACION_OK)
            {
                log_info(logger, "## Query ID: [%d] - Write en File [%s:%s] - Bloque Lógico: [%d]", 0, "FILE", "TAG", 0);
            }
            else
            {
                log_error(logger, "Error al escribir bloque por el worker '%d': %d", worker->id, response);
            }
            break;
        }
        case READ:
        {
            RespuestaOperacionFS response = manejar_operacion_fs(LEER_BLOQUE, "", "", -1, NULL, 0);
            if (response == OPERACION_OK)
            {
                log_info(logger, "## Query ID: [%d] - Read en File [%s:%s] - Bloque Lógico: [%d]", 0, "FILE", "TAG", 0);
            }
            else
            {
                log_error(logger, "Error al leer bloque por el worker '%d': %d", worker->id, response);
            }
            break;
        }
        case TAG:
        {
            RespuestaOperacionFS response = manejar_operacion_fs(TAG_FILE, "", "", -1, NULL, 0);
            if (response == OPERACION_OK)
            {
                log_info(logger, "## Query ID: [%d] - Tag Creado [%s:%s]", 0, "FILE", "TAG");
            }
            else
            {
                log_error(logger, "Error al taggear archivo por el worker '%d': %d", worker->id, response);
            }
            break;
        }
        case COMMIT:
        {
            RespuestaOperacionFS response = manejar_operacion_fs(COMMIT_TAG, "", "", -1, NULL, 0);
            if (response == OPERACION_OK)
            {
                log_info(logger, "## Query ID: [%d] - Commit en File [%s:%s]", 0, "FILE", "TAG");
            }
            else
            {
                log_error(logger, "Error al commitear tag por el worker '%d': %d", worker->id, response);
            }
            break;
        }
        case FLUSH:
        {
            // Aca se manejarían las operaciones específicas del worker
            log_info(logger, "Operación %d recibida del worker '%d'", cod_op_worker, worker->id);
            break;
        }
        case DELETE:
            // Aca se manejarían las operaciones específicas del worker
            log_info(logger, "Operación %d recibida del worker '%d'", cod_op_worker, worker->id);
        case ERROR:
        case -1:
        {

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

            log_error(logger, "## Se desconecta el Worker [#%d] - Cantidad de Workers: [%d]", worker->id, list_size(lista_workers));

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