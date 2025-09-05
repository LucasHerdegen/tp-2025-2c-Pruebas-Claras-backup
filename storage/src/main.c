#include "main.h"

t_config* config_file;
ConfigStorage config_storage;
t_log* logger;


static void inicializar_storage()
{   
    config_file = config_create("storage.config");
    if (!config_file)
    {
        printf("No se pudo crear el config (storage.config).");
        return EXIT_FAILURE;
    }

    config_storage.puerto_escucha = config_get_int_value(config_file, "PUERTO_ESCUCHA");
    config_storage.fresh_start = strcmp(config_get_string_value(config_file, "FRESH_START"), "TRUE") == 0;
    config_storage.punto_montaje = config_get_string_value(config_file, "PUNTO_MONTAJE");
    config_storage.retardo_operaciones = config_get_int_value(config_file, "RETARDO_OPERACION");
    config_storage.retardo_acceso_a_bloque = config_get_int_value(config_file, "RETARDO_ACCESO_BLOQUE");
    config_storage.log_level = log_level_from_string(config_get_string_value(config_file, "LOG_LEVEL"));

    logger = log_create("storage.log", "STORAGE", true, config_storage.log_level);
    if (!logger)
    {
        printf("Ha ocurrido un error a la hora de inicializar el logger...");
        return EXIT_FAILURE;
    }
}

int main(int argc, char* argv[]) 
{
    inicializar_storage();

    config_destroy(config_file);
    log_destroy(logger);

    return 0;
}


