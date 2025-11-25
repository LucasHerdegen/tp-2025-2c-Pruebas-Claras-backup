#include "main.h"

static void inicializar_config(char *puerto_escucha, bool fresh_start, char *punto_montaje, int retardo_operaciones, int retardo_acceso_bloque, t_log_level log_level);
static void destruir_config();

ConfigStorage config_storage;
t_log *logger;
t_dictionary *diccionario_mutex_file_tag;

pthread_mutex_t mutex_workers = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_bitmap = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_hashes = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_lock_manager = PTHREAD_MUTEX_INITIALIZER;

t_list *lista_workers;

void *g_bitmap_data;
int g_bitmap_size_bytes;

int main(int argc, char *argv[])
{
    logger = log_create("storage.log", "STORAGE", true, config_storage.log_level);
    if (!logger)
    {
        printf("Ha ocurrido un error a la hora de inicializar el logger...");
        return EXIT_FAILURE;
    }

    if (argc != 2)
    {
        log_error(logger, "Cantidad de argumentos incorrecta.");
        return EXIT_FAILURE;
    }

    diccionario_mutex_file_tag = dictionary_create();

    char *config_path = argv[1];

    t_config *config_file = config_create(config_path);
    if (!config_file)
    {
        log_error(logger, "No se pudo abrir el archivo de configuracion en la ruta: %s", config_path);
        return EXIT_FAILURE;
    }
    log_info(logger, "Archivo de configuracion en uso: %s \n", config_path);

    g_bitmap_data = NULL;
    g_bitmap_size_bytes = 0;

    inicializar_config(
        config_get_string_value(config_file, "PUERTO_ESCUCHA"),
        strcmp(config_get_string_value(config_file, "FRESH_START"), "TRUE") == 0,
        config_get_string_value(config_file, "PUNTO_MONTAJE"),
        config_get_int_value(config_file, "RETARDO_OPERACION"),
        config_get_int_value(config_file, "RETARDO_ACCESO_BLOQUE"),
        log_level_from_string(config_get_string_value(config_file, "LOG_LEVEL")));

    config_destroy(config_file);

    lista_workers = list_create();

    inicializar_filesystem();

    log_info(logger, "Config General: \n PUERTO_ESCUCHA: %s \n FRESH_START: %s \n PUNTO_MONTAJE: %s \n RETARDO_OPERACION: %d \n RETARDO_ACCESO_BLOQUE: %d \n LOG_LEVEL: %d \n",
             config_storage.puerto_escucha,
             config_storage.fresh_start ? "TRUE" : "FALSE",
             config_storage.punto_montaje,
             config_storage.retardo_operaciones,
             config_storage.retardo_acceso_a_bloque,
             config_storage.log_level);

    log_info(logger, "Config SuperBlock: \n FS_SIZE: %d \n BLOCK_SIZE: %d \n BLOCKS_COUNT: %d \n",
             super_block.fs_size,
             super_block.block_size,
             super_block.blocks_count);

    log_warning(logger, "----- Inicia Traza de Ejecucion -----");

    // ! IMPORTANTE QUE VAYA DESPUES DE INICIALIZAR EL FILESYSTEM. De lo contrario, no va a poder acceder al TAM_BLOQUE
    pthread_t hilo_servidor_workers = lanzar_servidor_workers();

    // esperar a que termine el hilo del servidor de workers
    pthread_join(hilo_servidor_workers, NULL);

    pthread_mutex_destroy(&mutex_workers);

    pthread_mutex_destroy(&mutex_bitmap);
    pthread_mutex_destroy(&mutex_hashes);
    pthread_mutex_destroy(&mutex_lock_manager);

    list_destroy(lista_workers);
    destruir_config();
    log_destroy(logger);

    return 0;
}

static void inicializar_config(char *puerto_escucha, bool fresh_start, char *punto_montaje, int retardo_operaciones, int retardo_acceso_bloque, t_log_level log_level)
{
    config_storage.puerto_escucha = strdup(puerto_escucha);
    config_storage.fresh_start = fresh_start;

    config_storage.punto_montaje = malloc(strlen(punto_montaje));
    strcpy(config_storage.punto_montaje, punto_montaje);

    config_storage.retardo_operaciones = retardo_operaciones;
    config_storage.retardo_acceso_a_bloque = retardo_acceso_bloque;
    config_storage.log_level = log_level;
}

static void destruir_config()
{
    free(config_storage.punto_montaje);
}
