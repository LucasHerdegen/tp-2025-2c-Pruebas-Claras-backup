#include "main.h"

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        perror("Parámetros insuficientes");
        exit(EXIT_FAILURE);
    }

    iniciar_master(argv[1]);

    iniciar_servidor_qw();

    iniciar_planificador();

    while (true) sleep(10);

    return EXIT_SUCCESS;
}

void iniciar_master(char* config_file)
{
    config = config_create(config_file);

    if (!config)
    {
        perror("config_create");
        exit(EXIT_FAILURE);
    }

    config_master.puerto_escucha = strdup(config_get_string_value(config, "PUERTO_ESCUCHA"));
    config_master.algoritmo_planificacion = strdup(config_get_string_value(config, "ALGORITMO_PLANIFICACION"));
    config_master.tiempo_aging = config_get_int_value(config, "TIEMPO_AGING");
    config_master.log_level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));

    config_destroy(config);
    
    logger = log_create("master.log", "Master", true, config_master.log_level);

    if (!logger)
    {
        perror("log_create");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Puerto escucha: %s", config_master.puerto_escucha);
    log_info(logger, "Algoritmo planificación: %s", config_master.algoritmo_planificacion);
    log_info(logger, "Tiempo aging: %d", config_master.tiempo_aging);

    lista_new = list_create();
    lista_ready = list_create();
    lista_exec = list_create();
    lista_exit = list_create();
    lista_workers = list_create();

    sem_init(&sem_cantidad_ready, 0, 0);   // Inicia en 0 (no hay queries)
    sem_init(&sem_cantidad_workers, 0, 0);
}