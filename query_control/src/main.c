#include "main.h"

t_log* logger;
t_config* config;
t_config_query config_query;

int main(int argc, char* argv[])
{
    if (argc != 4)
    {
        perror("Parámetros insuficientes.");
        exit(EXIT_FAILURE);
    }

    char* config_file = strdup(argv[1]);
    char* query_file = strdup(argv[2]);
    uint32_t prioridad = (uint32_t)atoi(argv[3]);

    iniciar_query(config_file);

    int socket_datos = crear_conexion(config_query.ip_master, config_query.puerto_master);

    int socket_monitor = crear_conexion(config_query.ip_master, config_query.puerto_master);

    if (socket_datos == -1 || socket_monitor == -1)
    {
        log_error(logger, "No se pudo establecer conexión con Master... Terminando programa.");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "## Conexión al Master exitosa. IP: %s, Puerto: %s",
            config_query.ip_master, config_query.puerto_master);

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = HANDSHAKE_MASTER_QUERY_ESCUCHA;
    agregar_a_paquete(paquete, query_file, strlen(query_file) + 1);
    agregar_a_paquete(paquete, &prioridad, sizeof(uint32_t));
    enviar_paquete(paquete, socket_datos);
    eliminar_paquete(paquete);

    int handshake_op = recibir_operacion(socket_datos);
    if (handshake_op != HANDSHAKE_MASTER_QUERY_ESCUCHA)
    {
        log_error(logger, "Error: no se pudo establecer correctamente la conexión con Master");
        return -1;
    }

    t_list* handshake_data = recibir_paquete(socket_datos);
    uint32_t qid = *(uint32_t*)list_get(handshake_data, 0);
    list_destroy_and_destroy_elements(handshake_data, free);

    paquete = crear_paquete();
    paquete->codigo_operacion = HANDSHAKE_MASTER_QUERY_MONITOR;
    agregar_a_paquete(paquete, &qid, sizeof(uint32_t));
    enviar_paquete(paquete, socket_monitor);
    eliminar_paquete(paquete);


    log_info(logger, "## Solicitud de ejecución de Query: %s, prioridad: %u, ID asignado: %u",
            query_file, prioridad, qid);

    t_list* master_data = NULL;
    int mensaje_master;

    while (true)
    {
        mensaje_master = recibir_operacion(socket_datos);

        switch(mensaje_master)
        {
            case LECTURA_ARCHIVO:
                master_data = recibir_paquete(socket_datos);

                if (!master_data)
                {
                    log_error(logger, "Se recibió un paquete nulo... Ignorando.");
                    break;
                }

                if (list_size(master_data) < 2)
                {
                    log_error(logger, "Se recibió un formato inesperado de Master... Ignorando");
                    break;
                }

                char* file = list_get(master_data, 0);
                char* tag = list_get(master_data, 1);
                char* contenido = list_get(master_data, 2);

                log_info(logger, "## Lectura realizada: Archivo %s:%s, contenido: %s", file, tag, contenido);

                list_destroy_and_destroy_elements(master_data, free);

                break;

            case FINALIZACION:
                master_data = recibir_paquete(socket_datos);

                char* motivo = list_get(master_data, 0);

                log_info(logger, "## Query Finalizada - %s", motivo);

                list_destroy_and_destroy_elements(master_data, free);

                terminar_query(socket_datos, socket_monitor, config_file, query_file);

                break;
            
            case EJECUCION:
                master_data = recibir_paquete(socket_datos);

                uint32_t pc = *(uint32_t*)list_get(master_data, 0);

                log_info(logger, "## Ejecutando desde PC: %u", pc);

                list_destroy_and_destroy_elements(master_data, free);

                break;

            case DESALOJO:
                master_data = recibir_paquete(socket_datos);

                uint32_t new_pc = *(uint32_t*)list_get(master_data, 0);
                char* motivo_desalojo = strdup((char*)list_get(master_data, 1));

                if (strcmp(motivo_desalojo, "Fin de instrucciones") != 0)
                {
                    log_info(logger, "## Query Finalizada - %s", motivo_desalojo);

                    list_destroy_and_destroy_elements(master_data, free);

                    terminar_query(socket_datos, socket_monitor, config_file, query_file);   
                }

                list_destroy_and_destroy_elements(master_data, free);

                log_info(logger, "## Query Desalojada - PC: %u", new_pc);

                break;
                
            case -1:
                log_error(logger, "## Query Finalizada - Desconexión Master");

                terminar_query(socket_datos, socket_monitor, config_file, query_file);
                
                break;

            default:
                log_warning(logger,
                    "Se recibió un mensaje desconocido de Master... Ignorando.");
                    
                break;
        }
    }

    return 0;
}

void iniciar_query(char* config_file)
{
    config = config_create(config_file);

    if (!config)
    {
        perror("config_create");
        exit(EXIT_FAILURE);
    }

    config_query.ip_master = config_get_string_value(config, "IP_MASTER");
    config_query.puerto_master = config_get_string_value(config, "PUERTO_MASTER");
    config_query.level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));

    logger = log_create("query.log", "Query", true, config_query.level);

    if (!logger)
    {
        perror("log_create");
        exit(EXIT_FAILURE);
    }
}

void terminar_query(int socket_datos, int socket_monitor, char* config_file, char* query_file)
{
    log_destroy(logger);
    config_destroy(config);
    
    liberar_conexion(socket_datos);
    liberar_conexion(socket_monitor);

    free(config_file);
    free(query_file);

    exit(EXIT_SUCCESS);
}