#include "operaciones_fs_helper.h"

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