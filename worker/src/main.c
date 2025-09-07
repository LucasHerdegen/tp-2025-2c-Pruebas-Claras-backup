#include "main.h"

int main(int argc, char* argv[]) {
    if (argc != 3)
    {
        perror("Parámetros insuficientes.");
        exit(EXIT_FAILURE);
    }

    iniciar_worker(config);

    int socket_master = crear_conexion(config_worker.ip_master, config_worker.puerto_master);
    if(socket_master == -1)
    {
        log_error(logger,"No se pudo crear la conexion con master");
        exit(1);
    }
    
    log_info(logger, "Se creó una conexión con master!");

    int socket_storage = crear_conexion(config_worker.ip_storage, config_worker.puerto_storage);
    if(socket_storage == -1)
    {
        log_error(logger,"No se pudo crear la conexion con storage");
        exit(1);
    }

    log_info(logger, "Se creó una conexión con storage!");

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
    config_worker.tam_memoria = config_get_string_value(config, "TAM_MEMORIA");
    config_worker.retardo_memoria = config_get_string_value(config, "RETARDO_MEMORIA");
    config_worker.algoritmo_reemplazo = config_get_string_value(config, "ALGORITMO_REEMPLAZO");
    config_worker.path_scripts = config_get_string_value(config, "PATH_SCRIPTS");
    config_worker.level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));

    logger = log_create("worker.log", "Worker", true, config_worker.level);

    if (!logger)
    {
        perror("log_create");
        exit(EXIT_FAILURE);
    }
}