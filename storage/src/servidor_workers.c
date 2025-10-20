#include "servidor_workers.h"

static void enviar_tam_bloque(int worker_socket);
static void *handle_conexion_worker(void *arg);
static void *servidor_workers(void *args);
static Worker *buscar_o_crear_worker(int id, int socket);
static void handle_operaciones_worker(Worker *worker);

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

static t_paquete *trigger_operaciones(op_code_worker_storage op, t_list *data, Worker *worker)
{
    t_paquete *res_paquete = crear_paquete();
    // * Si queres mockear todos los resultados ajusta esta variable a true.
    bool mockeando = false;

    switch (op)
    {
    case CREATE:
    {
        if (mockeando)
            break;
        char *file = list_get(data, 0);
        char *tag = list_get(data, 1);

        RespuestaOperacionFS response = crear_file(file, tag);

        response == OPERACION_OK ? log_info(logger, "## Query ID: [%d] - File Creado [%s:%s]", 0, file, tag) : log_error(logger, "Error al crear archivo por el worker '%d': %d", worker->id, response);

        break;
    }
    case TRUNCATE:
    {
        if (mockeando)
            break;
        char *file = list_get(data, 0);
        char *tag = list_get(data, 1);
        uint32_t tamanio = *(uint32_t *)list_get(data, 2);

        RespuestaOperacionFS response = truncar_archivo(file, tag, tamanio);

        response == OPERACION_OK ? log_info(logger, "## Query ID: [%d] - File Truncado [%s:%s] - Tamaño: [%d]", 0, file, tag, tamanio) : log_error(logger, "Error al truncar archivo por el worker '%d': %d", worker->id, response);

        break;
    }
    case READ:
    {
        if (mockeando)
            break;
        char *nombre_archivo = list_get(data, 0);
        char *tag = list_get(data, 1);
        int numero_bloque_logico = *(int *)list_get(data, 2);

        RespuestaLecturaFS response = leer_bloque(nombre_archivo, tag, numero_bloque_logico);

        // TODO: Borrar estos logs luego de estar 100% de que funciona
        if (response.res_cod_op == OPERACION_OK && response.contenido != NULL)
        {
            log_info(logger, "Contenido: [%s]", (char *)response.contenido);
        }

        t_paquete *paquete_respuesta = crear_paquete();
        paquete_respuesta->codigo_operacion = READ;
        // TODO: hace falta mandar el res_cod_op? Worker va a manejarlo en caso de no ser satisfactorio?
        agregar_a_paquete(paquete_respuesta, &response.res_cod_op, sizeof(RespuestaOperacionFS));

        if (response.res_cod_op == OPERACION_OK)
        {
            // TODO: Recibir el Query ID desde el worker y usarlo en el log
            log_info(logger, "## Query ID: [%d] - Read en File [%s:%s] - Bloque Lógico: [%d]", 0, nombre_archivo, tag, numero_bloque_logico);

            agregar_a_paquete(paquete_respuesta, response.contenido, super_block.block_size);

            free(response.contenido);
        }
        else
        {
            log_error(logger, "Error al leer bloque por el worker '%d': %d", worker->id, response.res_cod_op);
        }

        enviar_paquete(paquete_respuesta, worker->socket);
        eliminar_paquete(paquete_respuesta);

        break;
    }
    // TODO: revisar log de nuevo file:tag creado. No tendria que ir el nuevo?
    case TAG:
    {
        if (mockeando)
            break;
        char *file_origen = list_get(data, 0);
        char *tag_origen = list_get(data, 1);
        char *file_destino = list_get(data, 2);
        char *tag_destino = list_get(data, 3);
        log_info(logger, "Taggeando archivo %s:%s a %s:%s", file_origen, tag_origen, file_destino, tag_destino);

        RespuestaOperacionFS response = tag_file(file_origen, tag_origen, file_destino, tag_destino);

        response == OPERACION_OK ? log_info(logger, "## Query ID: [%d] - Tag Creado [%s:%s]", 0, file_destino, tag_destino) : log_error(logger, "Error al taggear archivo por el worker '%d': %d", worker->id, response);

        break;
    }
    case COMMIT:
    {
        if (mockeando)
            break;
        char *file = list_get(data, 0);
        char *tag = list_get(data, 1);

        RespuestaOperacionFS response = commit_tag(file, tag);

        response == OPERACION_OK ? log_info(logger, "## Query ID: [%d] - Commit Realizado [%s:%s]", 0, file, tag) : log_error(logger, "Error al commitear archivo por el worker '%d': %d", worker->id, response);

        break;
    }
    case ESCRIBIR_BLOQUE:
    {
        if (mockeando)
            break;
        char *file = list_get(data, 0);
        char *tag = list_get(data, 1);
        int id_bloque_logico = *(int *)list_get(data, 2);
        void *buffer_a_escribir = list_get(data, 3);

        RespuestaOperacionFS response = escribir_bloque(file, tag, buffer_a_escribir, id_bloque_logico);
        response == OPERACION_OK ? log_info(logger, "## Query ID: [%d] - Bloque Escrito [%s:%s] - Bloque Lógico: [%d]", 0, file, tag, id_bloque_logico) : log_error(logger, "Error al escribir bloque por el worker '%d': %d", worker->id, response);
        break;
    }
    case DELETE:
    {
        if (mockeando)
            break;
        char *file = list_get(data, 0);
        char *tag = list_get(data, 1);
        RespuestaOperacionFS response = eliminar_tag(file, tag);
        response == OPERACION_OK ? log_info(logger, "## Query ID: [%d] - File Eliminado [%s:%s]", 0, file, tag) : log_error(logger, "Error al eliminar archivo por el worker '%d': %d", worker->id, response);
        break;
    }
    default:
        log_warning(logger, "Operación desconocida recibida del worker '%d': %d", worker->id, op);
        break;
    }

    return res_paquete;
}

static void handle_operaciones_worker(Worker *worker)
{
    while (true)
    {
        int cod_op_worker = recibir_operacion(worker->socket);

        if (cod_op_worker == -1)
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

        t_list *data = recibir_paquete(worker->socket);

        t_paquete *res_paquete = trigger_operaciones(cod_op_worker, data, worker);

        usleep(config_storage.retardo_operaciones * 1000);

        enviar_paquete(res_paquete, worker->socket);

        list_destroy_and_destroy_elements(data, free);
        eliminar_paquete(res_paquete);
    }
}

void lanzar_servidor_workers()
{
    pthread_t hilo_servidor_workers;
    pthread_create(&hilo_servidor_workers, NULL, (void *)servidor_workers, NULL);
    pthread_detach(hilo_servidor_workers);
}