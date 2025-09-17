#include "metadata_handler.h"

static char *lista_a_string(t_list *lista_bloques)
{
    char *string_bloques = string_new();
    string_append(&string_bloques, "[");

    for (int i = 0; i < list_size(lista_bloques); i++)
    {
        int id_bloque = *(int *)list_get(lista_bloques, i);
        char *id_str = string_itoa(id_bloque);
        string_append(&string_bloques, id_str);

        if (i < list_size(lista_bloques) - 1)
        {
            string_append(&string_bloques, ",");
        }
        free(id_str);
    }

    string_append(&string_bloques, "]");
    return string_bloques;
}

void destruir_metadata(METADATA *metadata)
{
    if (metadata != NULL)
    {
        list_destroy(metadata->bloques);
        free(metadata);
    }
}

char *generar_path_metadata(char *nombre_file, char *tag)
{
    char *path_final = string_from_format(
        "%s/%s/%s/metadata.config",
        rutas_storage.ruta_files,
        nombre_file,
        tag);

    return path_final;
}

void escribir_metadata(char *nombre_file, char *tag, METADATA *metadata)
{
    char *path_metadata = generar_path_metadata(nombre_file, tag);
    FILE *archivo = fopen(path_metadata, "w");

    fprintf(archivo, "TAMAÑO=%d\n", metadata->tamanio);
    fprintf(archivo, "ESTADO=%s\n", (metadata->estado == COMMITED) ? "COMMITED" : "WORK_IN_PROGRESS");

    char *bloques_str = lista_a_string(metadata->bloques);
    fprintf(archivo, "BLOCKS=%s\n", bloques_str);

    free(bloques_str);
    fclose(archivo);
    free(path_metadata);
}

METADATA *cargar_metadata(char *nombre_file, char *tag)
{
    METADATA *nueva_metadata = malloc(sizeof(METADATA));
    char *path_metadata = generar_path_metadata(nombre_file, tag);

    t_config *config = config_create(path_metadata);
    free(path_metadata);

    if (config == NULL)
    {
        free(nueva_metadata);
        return NULL;
    }

    nueva_metadata->tamanio = config_get_int_value(config, "TAMAÑO");

    char *estado_str = config_get_string_value(config, "ESTADO");
    nueva_metadata->estado = (strcmp(estado_str, "COMMITED") == 0) ? COMMITED : WORK_IN_PROGRESS;

    nueva_metadata->bloques = list_create();
    char **bloques_array_str = config_get_array_value(config, "BLOCKS");

    for (int i = 0; bloques_array_str[i] != NULL; i++)
    {
        int *id_bloque = malloc(sizeof(int));
        *id_bloque = atoi(bloques_array_str[i]);
        list_add(nueva_metadata->bloques, id_bloque);
    }

    string_array_destroy(bloques_array_str);
    config_destroy(config);

    return nueva_metadata;
}