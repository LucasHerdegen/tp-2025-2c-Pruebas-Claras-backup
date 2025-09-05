#include "operaciones_fs.h"

static void crear_file(char *file_name, char *initial_tag)
{
    log_info(logger, "Creando archivo: %s con etiqueta inicial: %s", file_name, initial_tag);

    char *ruta_file = string_from_format("%s/%s", rutas_storage.ruta_files, file_name);

    struct stat st = {0};
    if (stat(ruta_file, &st) == 0)
    {
        log_error(logger, "Error al crear: El File '%s' ya existe.", file_name);
        free(ruta_file);
        return;
    }

    char *ruta_tag = string_from_format("%s/%s", ruta_file, initial_tag);
    char *ruta_logical_blocks = string_from_format("%s/logical_blocks", ruta_tag);
    char *ruta_metadata = string_from_format("%s/metadata.config", ruta_tag);

    if (mkdir(ruta_file, 0777) == -1 || mkdir(ruta_tag, 0777) == -1 || mkdir(ruta_logical_blocks, 0777) == -1)
    {
        log_error(logger, "Error al crear la estructura de directorios para %s. Error: %s", file_name, strerror(errno));
    }
    else
    {
        FILE *metadata_file = fopen(ruta_metadata, "w");
        if (metadata_file != NULL)
        {
            fprintf(metadata_file, "TAMAÑO=0\nESTADO=WORK_IN_PROGRESS\nBLOCKS=[]\n");
            fclose(metadata_file);
            log_info(logger, "File '%s:%s' creado exitosamente.", file_name, initial_tag);
        }
        else
        {
            log_error(logger, "No se pudo crear el archivo metadata.config. Error: %s", strerror(errno));
        }
    }

    free(ruta_file);
    free(ruta_tag);
    free(ruta_logical_blocks);
    free(ruta_metadata);
}

static void truncar_archivo(int size)
{
}

static void tag_file()
{
}

static void commit_tag(char *file_name, char *tag)
{
}

static void escribir_bloque(char *file_name, char *tag, void *data)
{
}

static void leer_bloque(char *file_name, char *tag, int bloque_logico)
{
}

static void eliminar_tag(char *file_name, char *tag)
{
}

void manejar_operacion_fs(OperacionFS operacion, char *file_name, char *tag, int bloque_logico, void *data, int size)
{
    switch (operacion)
    {
    case CREAR_FILE:
        pthread_mutex_lock(&mutex_filesystem_ops);
        crear_file(file_name, tag);
        pthread_mutex_unlock(&mutex_filesystem_ops);
        break;
    case TRUNCAR_FILE:
        pthread_mutex_lock(&mutex_filesystem_ops);
        truncar_archivo(size);
        pthread_mutex_unlock(&mutex_filesystem_ops);
        break;
    case TAG_FILE:
        pthread_mutex_lock(&mutex_filesystem_ops);
        tag_file();
        pthread_mutex_unlock(&mutex_filesystem_ops);
        break;
    case COMMIT_TAG:
        pthread_mutex_lock(&mutex_filesystem_ops);
        commit_tag(file_name, tag);
        pthread_mutex_unlock(&mutex_filesystem_ops);
        break;
    case ESCRIBIR_BLOQUE:
        pthread_mutex_lock(&mutex_filesystem_ops);
        escribir_bloque(file_name, tag, data);
        pthread_mutex_unlock(&mutex_filesystem_ops);
        break;
    case LEER_BLOQUE:
        pthread_mutex_lock(&mutex_filesystem_ops);
        leer_bloque(file_name, tag, bloque_logico);
        pthread_mutex_unlock(&mutex_filesystem_ops);
        break;
    case ELIMINAR_TAG:
        pthread_mutex_lock(&mutex_filesystem_ops);
        eliminar_tag(file_name, tag);
        pthread_mutex_unlock(&mutex_filesystem_ops);
        break;
    default:
        log_error(logger, "Operación no reconocida.");
        break;
    }
}