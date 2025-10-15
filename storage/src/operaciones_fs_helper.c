#include "operaciones_fs_helper.h"

void eliminar_directorio_recursivamente(const char *path)
{
    DIR *sub_directorio = opendir(path);
    if (sub_directorio == NULL)
    {
        return;
    }

    struct dirent *entrada;

    while ((entrada = readdir(sub_directorio)) != NULL)
    {
        if (strcmp(entrada->d_name, ".") == 0 || strcmp(entrada->d_name, "..") == 0)
        {
            continue;
        }

        int size_sub_ruta = snprintf(NULL, 0, "%s/%s", path, entrada->d_name);
        char *sub_ruta = malloc(size_sub_ruta + 1);
        snprintf(sub_ruta, size_sub_ruta + 1, "%s/%s", path, entrada->d_name);

        if (entrada->d_type == DT_DIR)
        {
            eliminar_directorio_recursivamente(sub_ruta);
        }
        else
        {
            remove(sub_ruta);
        }
        free(sub_ruta);
    }

    closedir(sub_directorio);

    int res = rmdir(path);
    if (res == -1)
    {
        log_error(logger, "Error al eliminar el directorio: %s", path);
    }
}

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

int copiar_contenido_archivos(char *source_path, char *dest_path)
{
    FILE *source_file = fopen(source_path, "rb");
    if (source_file == NULL)
    {
        log_error(logger, "Error al abrir archivo fuente %s: %s", source_path, strerror(errno));
        return -1;
    }

    FILE *dest_file = fopen(dest_path, "wb");
    if (dest_file == NULL)
    {
        log_error(logger, "Error al crear archivo destino %s: %s", dest_path, strerror(errno));
        fclose(source_file);
        return -1;
    }

    char buffer[4096];
    size_t n;
    while ((n = fread(buffer, 1, sizeof(buffer), source_file)) > 0)
    {
        if (fwrite(buffer, 1, n, dest_file) != n)
        {
            log_error(logger, "Error de escritura en archivo destino %s: %s", dest_path, strerror(errno));
            fclose(source_file);
            fclose(dest_file);
            return -1;
        }
    }

    if (ferror(source_file))
    {
        log_error(logger, "Error de lectura en archivo fuente %s: %s", source_path, strerror(errno));
        fclose(source_file);
        fclose(dest_file);
        return -1;
    }

    fclose(source_file);
    fclose(dest_file);
    return 0;
}

bool existe_file_tag(char *file_name, char *tag)
{
    char *ruta_tag = string_from_format("%s/%s/%s", rutas_storage.ruta_files, file_name, tag);
    struct stat st = {0};
    bool existe = (stat(ruta_tag, &st) == 0 && S_ISDIR(st.st_mode));
    free(ruta_tag);
    return existe;
}

bool escribir_bloque_fisico(char *path_bloque_fisico, void *data)
{
    // nota: importante abrir con wb+ para truncar el contenido original
    FILE *archivo_bloque = fopen(path_bloque_fisico, "wb+");
    if (archivo_bloque == NULL)
    {
        log_error(logger, "No se pudo abrir el bloque físico para escritura: %s", path_bloque_fisico);
        return false;
    }

    size_t bytes_escritos = fwrite(data, 1, super_block.block_size, archivo_bloque);
    if (bytes_escritos != super_block.block_size)
    {
        log_error(logger, "Error al escribir en el bloque físico: %s", path_bloque_fisico);
        fclose(archivo_bloque);
        return false;
    }

    fclose(archivo_bloque);
    return true;
}

int buscar_bloque_libre_en_bitmap()
{
    t_bitarray *bitarray_temporal = bitarray_create_with_mode(
        g_bitmap_data,
        g_bitmap_size_bytes,
        LSB_FIRST);

    for (int i = 0; i < super_block.blocks_count; i++)
    {
        if (!bitarray_test_bit(bitarray_temporal, i))
        {
            bitarray_destroy(bitarray_temporal);
            return i;
        }
    }

    bitarray_destroy(bitarray_temporal);
    return -1;
}

void marcar_bloque_ocupado_en_bitmap(int id_bloque)
{
    t_bitarray *bitarray_temporal = bitarray_create_with_mode(
        g_bitmap_data,
        g_bitmap_size_bytes,
        LSB_FIRST);

    bitarray_set_bit(bitarray_temporal, id_bloque);

    bitarray_destroy(bitarray_temporal);

    log_info(logger, "Bitmap: Se marcó como ocupado el bloque físico #%d.", id_bloque);
}

int copiar_contenido_archivo(const char *origen, const char *destino)
{
    FILE *f_origen = fopen(origen, "rb");
    FILE *f_destino = fopen(destino, "wb");
    if (f_origen == NULL || f_destino == NULL)
    {
        if (f_origen)
            fclose(f_origen);
        if (f_destino)
            fclose(f_destino);
        return -1;
    }

    char buffer[4096];
    size_t bytes_leidos;
    while ((bytes_leidos = fread(buffer, 1, sizeof(buffer), f_origen)) > 0)
    {
        fwrite(buffer, 1, bytes_leidos, f_destino);
    }

    fclose(f_origen);
    fclose(f_destino);
    return 0;
}

int copiar_directorio(const char *origen, const char *destino)
{
    DIR *dir_origen;
    struct dirent *entrada;
    struct stat stat_buf;
    int resultado = 0;

    if (mkdir(destino, 0777) != 0 && errno != EEXIST)
    {
        log_error(logger, "Error al crear directorio destino %s: %s", destino, strerror(errno));
        return -1;
    }

    if ((dir_origen = opendir(origen)) == NULL)
    {
        log_error(logger, "Error al abrir directorio fuente %s: %s", origen, strerror(errno));
        return -1;
    }

    while ((entrada = readdir(dir_origen)) != NULL)
    {
        if (strcmp(entrada->d_name, ".") == 0 || strcmp(entrada->d_name, "..") == 0)
        {
            continue;
        }

        char *path_completo_origen = string_from_format("%s/%s", origen, entrada->d_name);
        char *path_completo_destino = string_from_format("%s/%s", destino, entrada->d_name);

        if (lstat(path_completo_origen, &stat_buf) == -1)
        {
            log_error(logger, "Error en lstat para %s: %s", path_completo_origen, strerror(errno));
            resultado = -1;
            break;
        }

        if (S_ISDIR(stat_buf.st_mode))
        {
            if (copiar_directorio(path_completo_origen, path_completo_destino) != 0)
            {
                resultado = -1;
                break;
            }
        }
        else if (S_ISREG(stat_buf.st_mode))
        {
            if (copiar_contenido_archivo(path_completo_origen, path_completo_destino) != 0)
            {
                log_error(logger, "Error al copiar el archivo %s", path_completo_origen);
                resultado = -1;
                break;
            }
        }

        free(path_completo_origen);
        free(path_completo_destino);
    }

    closedir(dir_origen);
    return resultado;
}