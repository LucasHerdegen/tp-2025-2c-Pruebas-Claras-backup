#include "operaciones_fs_helper.h"

int count_bloques_fisicos_libres()
{
    int contador_libres = 0;
    t_bitarray *bitarray_temporal = bitarray_create_with_mode(
        g_bitmap_data,
        g_bitmap_size_bytes,
        LSB_FIRST);

    for (int i = 0; i < super_block.blocks_count; i++)
    {
        // bitarray_test_bit devuelve 'true' si el bit es 1 (ocupado)
        if (!bitarray_test_bit(bitarray_temporal, i))
        {
            contador_libres++;
        }
    }

    bitarray_destroy(bitarray_temporal);

    return contador_libres;
}

void *leer_contenido_bloque_fisico(int id_bloque_fisico)
{
    char *path_bloque = generar_path_bloque_fisico(id_bloque_fisico);
    FILE *archivo_bloque = fopen(path_bloque, "rb");

    if (archivo_bloque == NULL)
    {
        log_error(logger, "No se pudo abrir el bloque físico #%d para lectura.", id_bloque_fisico);
        free(path_bloque);
        return NULL;
    }

    void *buffer = malloc(super_block.block_size);
    fread(buffer, super_block.block_size, 1, archivo_bloque);

    fclose(archivo_bloque);
    free(path_bloque);

    return buffer;
}

int obtener_id_bloque_del_config(t_config *config, char *hash)
{
    char *nombre_bloque = config_get_string_value(config, hash);
    if (nombre_bloque == NULL)
    {
        return -1;
    }

    int id_bloque;
    sscanf(nombre_bloque, "block%d", &id_bloque);

    return id_bloque;
}

char *generar_nombre_bloque(int id_bloque_fisico)
{
    int digitos_padding = (super_block.blocks_count > 0) ? floor(log10(super_block.blocks_count)) + 1 : 1;

    char *nombre_bloque = string_from_format("block%0*d", digitos_padding, id_bloque_fisico);

    return nombre_bloque;
}

void agregar_linea_al_indice_en_disco(char *hash, char *nombre_bloque)
{
    FILE *archivo_index = fopen(rutas_storage.ruta_blocks_hash_index, "a");

    if (archivo_index == NULL)
    {
        log_error(logger, "No se pudo abrir 'blocks_hash_index.config' para agregar una nueva entrada.");
        return;
    }

    fprintf(archivo_index, "%s=%s\n", hash, nombre_bloque);

    fclose(archivo_index);
}

char *generar_path_bloque_fisico(int id_bloque_fisico)
{
    // Se calcula la cantidad de digitos necesarios para el padding con ceros.
    // Ej: Si hay 1000 bloques, se necesitan 4 digitos (0000-0999).
    int digitos_padding = (super_block.blocks_count > 0) ? floor(log10(super_block.blocks_count)) + 1 : 1;

    char *path_bloque = string_from_format(
        "%s/block%0*d.dat",
        rutas_storage.ruta_physical_blocks,
        digitos_padding,
        id_bloque_fisico);

    return path_bloque;
}

char *generar_path_bloque_logico(char *nombre_file, char *tag, int id_bloque_logico)
{
    int digitos_padding_logico = 6;

    char *path_bloque = string_from_format(
        "%s/%s/%s/logical_blocks/%0*d.dat",
        rutas_storage.ruta_files,
        nombre_file,
        tag,
        digitos_padding_logico,
        id_bloque_logico);

    return path_bloque;
}

void liberar_bloque_en_bitmap(int id_bloque)
{
    t_bitarray *bitarray_temporal = bitarray_create_with_mode(
        g_bitmap_data,
        g_bitmap_size_bytes,
        LSB_FIRST);

    bitarray_clean_bit(bitarray_temporal, id_bloque);

    bitarray_destroy(bitarray_temporal);

    log_info(logger, "Bitmap: Se liberó el bloque físico #%d.", id_bloque);
}