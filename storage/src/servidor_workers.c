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
    bool result;

    switch (op)
    {
    case CREATE:
    {
        char *nombre_archivo = list_get(data, 0);
        char *tag = list_get(data, 1);

        RespuestaOperacionFS response = crear_file(nombre_archivo, tag);

        if (response == OPERACION_OK)
        {
            log_info(logger, "## Query ID: [%d] - File Creado [%s:%s]", 0, "FILE", "TAG");
            result = true;
        }
            
        else
        {
            log_error(logger, "Error al crear archivo por el worker '%d': %d", worker->id, response);
            result = false;
        }

        agregar_a_paquete(res_paquete, &result, sizeof(bool));
            
        break;
    }
    case TRUNCATE:
    {
        char *nombre_archivo = list_get(data, 0);
        char *tag = list_get(data, 1);
        uint32_t tamanio = *(uint32_t*)list_get(data, 2);

        RespuestaOperacionFS response = truncar_archivo(nombre_archivo, tag, tamanio);

        if (response == OPERACION_OK)
        {
            log_info(logger, "## Query ID: [%d] - File Truncado [%s:%s] - Tamaño: [%d]", 0, "FILE", "TAG", 0);
            result = true;
        }

        else
        {
            log_error(logger, "Error al truncar archivo por el worker '%d': %d", worker->id, response);
            result = false;
        }
        
        agregar_a_paquete(res_paquete, &result, sizeof(bool));

        break;
    }
    /*
    case WRITE:
    {
        char *nombre_archivo = list_get(data, 0);
        char *tag = list_get(data, 1);
        void *contenido = list_get(data, 2);

        RespuestaOperacionFS response = escribir_bloque(nombre_archivo, tag, contenido);

        if (response == OPERACION_OK)
            log_info(logger, "## Query ID: [%d] - Write en File [%s:%s] - Bloque Lógico: [%d]", 0, "FILE", "TAG", 0);
        else
            log_error(logger, "Error al escribir bloque por el worker '%d': %d", worker->id, response);
        break;
    }
    */
   /*
    case READ:
    {
        char *nombre_archivo = list_get(data, 0);
        char *tag = list_get(data, 1);
        int numero_bloque = *(int *)list_get(data, 2);

        RespuestaLecturaFS response = leer_bloque(nombre_archivo, tag, numero_bloque);
        t_paquete *paquete_respuesta = crear_paquete();
        paquete_respuesta->codigo_operacion = READ;
        agregar_a_paquete(paquete_respuesta, &response.res_cod_op, sizeof(RespuestaOperacionFS));

        if (response.res_cod_op == OPERACION_OK)
            log_info(logger, "## Query ID: [%d] - Read en File [%s:%s] - Bloque Lógico: [%d]", 0, nombre_archivo, tag, numero_bloque);
        else
            log_error(logger, "Error al leer bloque por el worker '%d': %d", worker->id, response.res_cod_op);

        if (response.res_cod_op == OPERACION_OK)
        {
            // TODO: Recibir el Query ID desde el worker y usarlo en el log
            log_info(logger, "## Query ID: [%d] - Read en File [%s:%s] - Bloque Lógico: [%d]", 0, nombre_archivo, tag, numero_bloque);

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
    */

   //TODO: revisar log de nuevo file:tag creado. No tendria que ir el nuevo?
    case TAG:
    {
        char *file_origen = list_get(data, 0);
        char *tag_origen = list_get(data, 1);
        char *file_destino = list_get(data, 2);
        char *tag_destino = list_get(data, 3);

        RespuestaOperacionFS response = tag_file(file_origen, tag_origen, file_destino, tag_destino);

        if (response == OPERACION_OK)
        {
            log_info(logger, "## Query ID: [%d] - Tag Creado [%s:%s]", 0, "FILE", "TAG");
            result = true;
        }
            
        else
        {
            log_error(logger, "Error al taggear archivo por el worker '%d': %d", worker->id, response);
            result = false;
        }

        agregar_a_paquete(res_paquete, &result, sizeof(bool));
            
        break;
    }
    case COMMIT:
    {
        char *nombre_archivo = list_get(data, 0);
        char *tag = list_get(data, 1);

        RespuestaOperacionFS response = commit_tag(nombre_archivo, tag);

        if (response == OPERACION_OK)
        {
            log_info(logger, "## Query ID: [%d] - Commit en File:Tag [%s:%s]", 0, nombre_archivo, tag);
            result = true;
        }
            
        else
        {
            log_error(logger, "Error al commitear tag por el worker '%d': %d", worker->id, response);
            result = false;
        }

        agregar_a_paquete(res_paquete, &result, sizeof(bool));
            
        break;
    }
    case FLUSH:
    {
        // Aca se manejarían las operaciones específicas del worker
        log_info(logger, "Operación %d recibida del worker '%d'", op, worker->id);
        break;
    }
    case DELETE:
        // Aca se manejarían las operaciones específicas del worker
        log_info(logger, "Operación %d recibida del worker '%d'", op, worker->id);
    default:
        log_warning(logger, "Operación desconocida (%d) recibida del worker '%d'", op, worker->id);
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