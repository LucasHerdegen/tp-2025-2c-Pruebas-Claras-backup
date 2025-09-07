#include "main.h"

int main(int argc, char* argv[])
{
    if (argc != 3)
    {
        perror("Parámetros insuficientes.");
        exit(EXIT_FAILURE);
    }
    
    char* config_file = strdup(argv[1]);
    uint32_t id = (uint32_t)atoi(argv[2]);

    iniciar_worker(config_file);

    iniciar_conexiones(id);

    while(true);

    return 0;
}

void iniciar_worker(char* config_file)
{
    config = config_create(config_file);

    if (!config)
    {
        perror("config_create");
        exit(EXIT_FAILURE);
    }

    config_worker.ip_master = config_get_string_value(config, "IP_MASTER");
    config_worker.puerto_master = config_get_string_value(config, "PUERTO_MASTER");
    config_worker.ip_storage = config_get_string_value(config, "IP_STORAGE");
    config_worker.puerto_storage = config_get_string_value(config, "PUERTO_STORAGE");
    config_worker.tam_memoria = config_get_int_value(config, "TAM_MEMORIA");
    config_worker.retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
    config_worker.algoritmo_reemplazo = config_get_string_value(config, "ALGORITMO_REEMPLAZO");
    config_worker.path_scripts = config_get_string_value(config, "PATH_SCRIPTS");
    config_worker.level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));

    logger = log_create("worker.log", "Worker", true, config_worker.level);

    if (!logger)
    {
        perror("log_create");
        exit(EXIT_FAILURE);
    }
    
    log_info(logger, "IP Master: %s", config_worker.ip_master);
    log_info(logger, "Puerto Master: %s", config_worker.puerto_master);
    log_info(logger, "IP Storage: %s", config_worker.ip_storage);
    log_info(logger, "Puerto Master: %s", config_worker.puerto_storage);
    log_info(logger, "Tamaño memoria: %d", config_worker.tam_memoria);
    log_info(logger, "Retardo memoria: %d", config_worker.retardo_memoria);
    log_info(logger, "Algoritmo reemplazo: %s", config_worker.algoritmo_reemplazo);
    log_info(logger, "Path scripts: %s", config_worker.path_scripts);
    log_info(logger, "Log Level: %d", config_worker.level);
}

void iniciar_conexiones(uint32_t id)
{
    socket_master = crear_conexion(config_worker.ip_master, config_worker.puerto_master);

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = HANDSHAKE_MASTER_WORKER;
    agregar_a_paquete(paquete, &id, sizeof(uint32_t));

    int res = enviar_paquete(paquete, socket_master);
    eliminar_paquete(paquete);

    if (socket_master == -1 || res < 0)
    {
        log_error(logger, "No se pudo establecer la conexión con Master... Terminando.");
        exit(EXIT_FAILURE);
    }

    socket_storage = crear_conexion(config_worker.ip_storage, config_worker.puerto_storage);

    if (socket_storage == -1 && false)
    {
        log_error(logger, "No se pudo establecer la conexión con Storage... Terminando.");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "## Conexiones establecidas correctamente!");
}
