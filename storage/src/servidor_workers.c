#include "servidor_workers.h"

static void enviar_tam_bloque(int worker_socket);
static char *respuesta_op_to_string(RespuestaOperacionFS cod_op);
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

static char *respuesta_op_to_string(RespuestaOperacionFS cod_op)
{
    switch (cod_op)
    {
    case FILE_TAG_INEXISTENTE:
        return "File:Tag Inexistente";
        break;
    case FILE_TAG_PREEXISTENTE:
        return "File:Tag Preexistente";
        break;
    case ESPACIO_INSUFICIENTE:
        return "Espacio insuficiente";
        break;
    case ESCRITURA_NO_PERMITIDA:
        return "Escritura no permitida en el File:Tag especificado";
        break;
    case LECTURA_O_ESCRITURA_FUERA_DE_LIMITE:
        return "Lectura o escritura fuera de los límites del File:Tag";
        break;
    case ERROR_DESCONOCIDO:
        return "Operación desconocida o fallo inesperado";
        break;
    default:
        log_error(logger, "Error: Código de operación no reconocido");
        return "Código de operación no reconocido.";
        break;
    }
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
    uint32_t query_id = *(uint32_t *)list_get(data, 0);

    switch (op)
    {
    case CREATE:
    {
        char *file = list_get(data, 1);
        char *tag = list_get(data, 2);

        pthread_mutex_lock(&mutex_filesystem_ops);
        RespuestaOperacionFS response = crear_file(file, tag);
        pthread_mutex_unlock(&mutex_filesystem_ops);

        bool op_response_status = false;
        res_paquete->codigo_operacion = CREATE_RESPONSE;

        if (response == OPERACION_OK)
        {
            log_info(logger, "##%d - File Creado %s:%s", query_id, file, tag);
            op_response_status = true;
        }
        else
        {
            log_error(logger, "##%d - Error en CREATE: [%s]: Argumentos utilizados: File: %s | Tag: %s", query_id, respuesta_op_to_string(response), file, tag);
        }

        agregar_a_paquete(res_paquete, &op_response_status, sizeof(bool));

        break;
    }
    case TRUNCATE:
    {
        char *file = list_get(data, 1);
        char *tag = list_get(data, 2);
        uint32_t tamanio = *(uint32_t *)list_get(data, 3);

        pthread_mutex_lock(&mutex_filesystem_ops);
        RespuestaOperacionFS response = truncar_archivo(file, tag, tamanio, query_id);
        pthread_mutex_unlock(&mutex_filesystem_ops);

        bool op_response_status = false;
        res_paquete->codigo_operacion = TRUNCATE_RESPONSE;

        if (response == OPERACION_OK)
        {
            log_info(logger, "##%d - File Truncado %s:%s - Tamaño: %d", query_id, file, tag, tamanio);
            op_response_status = true;
        }
        else
        {
            log_error(logger, "##%d - Error en TRUNCATE: [%s]: Argumentos utilizados: File: %s | Tag: %s | Tamaño: %d", query_id, respuesta_op_to_string(response), file, tag, tamanio);
        }

        agregar_a_paquete(res_paquete, &op_response_status, sizeof(bool));

        break;
    }
    case FETCH_PAGE:
    {
        char *nombre_archivo = list_get(data, 1);
        char *tag = list_get(data, 2);
        int numero_bloque_logico = *(int *)list_get(data, 3);

        pthread_mutex_lock(&mutex_filesystem_ops);
        RespuestaLecturaFS response = leer_bloque(nombre_archivo, tag, numero_bloque_logico);
        pthread_mutex_unlock(&mutex_filesystem_ops);

        bool op_response_status = false;
        res_paquete->codigo_operacion = FETCH_PAGE_RESPONSE;

        if (response.res_cod_op == OPERACION_OK)
        {
            log_info(logger, "##%d - Bloque Lógico Leído %s:%s - Número de Bloque: %d", query_id, nombre_archivo, tag, numero_bloque_logico);
            op_response_status = true;

            agregar_a_paquete(res_paquete, &op_response_status, sizeof(bool));
            agregar_a_paquete(res_paquete, response.contenido, super_block.block_size);

            free(response.contenido);
        }
        else
        {
            agregar_a_paquete(res_paquete, &op_response_status, sizeof(bool));
            log_error(logger, "##%d - Error en FETCH PAGE: [%s]: Argumentos utilizados: File: %s | Tag: %s | Número de Bloque Logico: %d", query_id, respuesta_op_to_string(response.res_cod_op), nombre_archivo, tag, numero_bloque_logico);
        }

        break;
    }
    case TAG:
    {
        char *file_origen = list_get(data, 1);
        char *tag_origen = list_get(data, 2);
        char *file_destino = list_get(data, 3);
        char *tag_destino = list_get(data, 4);

        pthread_mutex_lock(&mutex_filesystem_ops);
        RespuestaOperacionFS response = tag_file(file_origen, tag_origen, file_destino, tag_destino, query_id);
        pthread_mutex_unlock(&mutex_filesystem_ops);

        bool op_response_status = false;

        res_paquete->codigo_operacion = TAG_RESPONSE;

        if (response == OPERACION_OK)
        {
            log_info(logger, "##%d - Tag Creado %s:%s", query_id, file_destino, tag_destino);
            op_response_status = true;
        }
        else
        {
            log_error(logger, "##%d - Error en TAG: [%s]: Argumentos utilizados: FileOrigen: %s | TagOrigen: %s | FileDestino: %s | TagDestino: %s", query_id, respuesta_op_to_string(response), file_origen, tag_origen, file_destino, tag_destino);
        }

        agregar_a_paquete(res_paquete, &op_response_status, sizeof(bool));

        break;
    }
    case COMMIT:
    {
        char *file = list_get(data, 1);
        char *tag = list_get(data, 2);

        pthread_mutex_lock(&mutex_filesystem_ops);
        RespuestaOperacionFS response = commit_tag(file, tag, query_id);
        pthread_mutex_unlock(&mutex_filesystem_ops);

        bool op_response_status = false;
        res_paquete->codigo_operacion = COMMIT_RESPONSE;

        if (response == OPERACION_OK)
        {
            log_info(logger, "##%d - Commit de File:Tag %s:%s", query_id, file, tag);
            op_response_status = true;
        }
        else
        {
            log_error(logger, "##%d - Error en COMMIT: [%s]: Argumentos utilizados: File: %s | Tag: %s", query_id, respuesta_op_to_string(response), file, tag);
        }

        agregar_a_paquete(res_paquete, &op_response_status, sizeof(bool));

        break;
    }
    case SWAP_PAGE:
    {
        char *file = list_get(data, 1);
        char *tag = list_get(data, 2);
        int id_bloque_logico = *(int *)list_get(data, 3);
        void *buffer_a_escribir = list_get(data, 4);

        pthread_mutex_lock(&mutex_filesystem_ops);
        RespuestaOperacionFS response = escribir_bloque(file, tag, buffer_a_escribir, id_bloque_logico, query_id);
        pthread_mutex_unlock(&mutex_filesystem_ops);

        bool op_response_status = false;
        res_paquete->codigo_operacion = SWAP_PAGE_RESPONSE;

        if (response == OPERACION_OK)
        {
            log_info(logger, "##%d - Bloque Lógico Escrito %s:%s - Número de Bloque: %d", query_id, file, tag, id_bloque_logico);
            op_response_status = true;
        }
        else
        {
            log_error(logger, "##%d - Error en SWAP PAGE: [%s]: Argumentos utilizados: File: %s | Tag: %s | Número de Bloque Logico: %d | Data: %s", query_id, respuesta_op_to_string(response), file, tag, id_bloque_logico, (char *)buffer_a_escribir);
        }

        agregar_a_paquete(res_paquete, &op_response_status, sizeof(bool));

        break;
    }
    case DELETE:
    {
        char *file = list_get(data, 1);
        char *tag = list_get(data, 2);

        pthread_mutex_lock(&mutex_filesystem_ops);
        RespuestaOperacionFS response = eliminar_tag(file, tag, query_id);
        pthread_mutex_unlock(&mutex_filesystem_ops);

        bool op_response_status = false;
        res_paquete->codigo_operacion = DELETE_RESPONSE;

        if (response == OPERACION_OK)
        {
            log_info(logger, "##%d - Tag Eliminado %s:%s", query_id, file, tag);
            op_response_status = true;
        }
        else
        {
            log_error(logger, "##%d - Error en DELETE: [%s]: Argumentos utilizados: File: %s | Tag: %s", query_id, respuesta_op_to_string(response), file, tag);
        }

        agregar_a_paquete(res_paquete, &op_response_status, sizeof(bool));

        break;
    }
    case FILESYSTEM_CHECK:
    {
        char* file = list_get(data, 1);
        char* tag = list_get(data, 2);
        
        bool existe = false;
        uint32_t size = 0;

        pthread_mutex_lock(&mutex_filesystem_ops);
        obtener_info_filetag(file, tag, &existe, &size);
        pthread_mutex_unlock(&mutex_filesystem_ops);

        res_paquete->codigo_operacion = FILESYSTEM_CHECK_RESPONSE;
        agregar_a_paquete(res_paquete, &existe, sizeof(bool));
        agregar_a_paquete(res_paquete, &size, sizeof(uint32_t));

        if (existe) 
            log_info(logger, "##%d - FILESYSTEM_CHECK %s:%s -> EXISTE (Size: %u)", query_id, file, tag, size);
        else 
            log_info(logger, "##%d - FILESYSTEM_CHECK %s:%s -> NO EXISTE", query_id, file, tag);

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
            int cantidad_workers = list_size(lista_workers) - 1;
            log_info(logger, "## Se desconecta el Worker [#%d] - Cantidad de Workers: [%d]", worker->id, cantidad_workers);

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

        t_list *data = recibir_paquete(worker->socket);

        t_paquete *res_paquete = trigger_operaciones(cod_op_worker, data, worker);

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