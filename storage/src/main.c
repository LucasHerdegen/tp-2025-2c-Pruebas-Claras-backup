#include "main.h"

t_config *config_file;
ConfigStorage config_storage;
t_log *logger;

pthread_mutex_t mutex_filesystem_ops;
pthread_mutex_t mutex_workers;

t_list *lista_workers;

static void inicializar_storage()
{
    config_file = config_create("storage.config");
    if (!config_file)
    {
        printf("No se pudo crear el config (storage.config).");
    }

    config_storage.puerto_escucha = config_get_int_value(config_file, "PUERTO_ESCUCHA");
    config_storage.fresh_start = strcmp(config_get_string_value(config_file, "FRESH_START"), "TRUE") == 0;
    config_storage.punto_montaje = config_get_string_value(config_file, "PUNTO_MONTAJE");
    config_storage.retardo_operaciones = config_get_int_value(config_file, "RETARDO_OPERACION");
    config_storage.retardo_acceso_a_bloque = config_get_int_value(config_file, "RETARDO_ACCESO_BLOQUE");
    config_storage.log_level = log_level_from_string(config_get_string_value(config_file, "LOG_LEVEL"));

    pthread_mutex_init(&mutex_filesystem_ops, NULL);
    pthread_mutex_init(&mutex_workers, NULL);
    lista_workers = list_create();

    logger = log_create("storage.log", "STORAGE", true, config_storage.log_level);
    if (!logger)
    {
        printf("Ha ocurrido un error a la hora de inicializar el logger...");
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char *argv[])
{
    inicializar_storage();
    inicializar_filesystem();

    pthread_mutex_destroy(&mutex_filesystem_ops);
    pthread_mutex_destroy(&mutex_workers);
    list_destroy(lista_workers);
    config_destroy(config_file);
    log_destroy(logger);

    return 0;
}
