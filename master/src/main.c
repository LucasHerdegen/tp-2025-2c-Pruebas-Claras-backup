#include "main.h"

int main(int argc, char* argv[])
{
    iniciar_master();

    iniciar_servidor_query();

    iniciar_servidor_worker();

    iniciar_planificador();

    while (true);

    return 0;
}

void iniciar_master()
{
    config = config_create("master.config");

    if (!config)
    {
        perror("config_create");
        exit(EXIT_FAILURE);
    }

    config_master.puerto_query = config_get_string_value(config, "PUERTO_QUERY");
    config_master.puerto_worker = config_get_string_value(config, "PUERTO_WORKER");
    config_master.algoritmo_planificacion = config_get_string_value(config, "ALGORITMO_PLANIFICACION");
    config_master.tiempo_aging = config_get_int_value(config, "TIEMPO_AGING");
    config_master.log_level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));
    config_master.grado_multiprogramacion = config_get_int_value(config, "GRADO_MULTIPROGRAMACION");

    logger = log_create("master.log", "Master", true, config_master.log_level);

    if (!logger)
    {
        perror("log_create");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Puerto query: %s", config_master.puerto_query);
    log_info(logger, "Puerto worker: %s", config_master.puerto_worker);
    log_info(logger, "Algoritmo planificación: %s", config_master.algoritmo_planificacion);
    log_info(logger, "Tiempo aging: %d", config_master.tiempo_aging);
    log_info(logger, "Grado multiprogramación: %d", config_master.grado_multiprogramacion);

    lista_ready = list_create();
    lista_exec = list_create();
    lista_exit = list_create();
    lista_workers = list_create();

    sem_init(&grado_multiprogramacion, 0, config_master.grado_multiprogramacion);
}