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

    int socket = crear_conexion(config_query.ip_master, config_query.puerto_master);

    if (socket == -1)
    {
        log_error(logger, "No se pudo establecer conexión con Master... Terminando programa.");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "## Conexión al Master exitosa. IP: %s, Puerto: %s",
            config_query.ip_master, config_query.puerto_master);

    t_paquete* paquete = crear_paquete();

    agregar_a_paquete(paquete, query_file, strlen(query_file));
    agregar_a_paquete(paquete, &prioridad, sizeof(uint32_t));
    paquete->codigo_operacion = HANDSHAKE_MASTER_QUERY;

    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);

    log_info(logger, "## Solicitud de ejecución de Query: %s, prioridad: %u",
            query_file, prioridad);

    while (true)
    {
        int mensaje_master = recibir_operacion(socket);

        switch(mensaje_master)
        {
            case LECTURA_ARCHIVO:
                /* ... */
                break;

            case FINALIZACION_QUERY:
                /* ... */
                break;
                
            case -1:
                log_error(logger, "Se desconectó Master... Terminando Query Control.");
                terminar_query();
                break;

            default:
                log_warning(logger, "Se recibió un mensaje desconocido de Master... Ignorando.");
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

    log_info(logger, "IP Master: %s", config_query.ip_master);
    log_info(logger, "Puerto Master: %s", config_query.puerto_master);
    log_info(logger, "Log Level: %d", config_query.level);
}

void terminar_query()
{
    log_destroy(logger);
    config_destroy(config);

    exit(EXIT_SUCCESS);
}