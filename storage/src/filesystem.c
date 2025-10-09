#include "filesystem.h"

t_config *config_superblock;
RutasStorage rutas_storage;
SuperBlock super_block;

static int crear_directorio_y_almacenar_ruta(const char* ruta_absoluta, const char* nombre_directorio, char** destino, mode_t permisos);
static int crear_archivo_y_almacenar_ruta(const char* ruta_absoluta, const char* nombre_archivo, char** destino);

void inicializar_filesystem()
{
    if (config_storage.fresh_start)
    {
        log_info(logger, "Iniciando el File System desde cero...");

        char *path_superblock = string_from_format("%s/superblock.config", config_storage.punto_montaje);
        config_superblock = config_create(path_superblock);
        free(path_superblock);
        super_block.block_size = config_get_int_value(config_superblock, "BLOCK_SIZE");
        super_block.fs_size = config_get_int_value(config_superblock, "FS_SIZE");
        super_block.blocks_count = super_block.fs_size / super_block.block_size;

        limpiar_directorio();

        crear_estructuras();

        crear_bloques_fisicos();

        //hashear_bloques();
        //pinchó hasheo. La dejo por las dudas

        inicializar_bitmap();

        crear_file("initial_file", "BASE");

        hashear_bloque_initial_file();
    }
    else
    {
        cargar_filesystem_preexistente();
    }

    cargar_bitmap_en_memoria();
}

void limpiar_directorio()
{
    log_info(logger, "Limpiando el directorio de montaje...");

    DIR *directorio_raiz;
    struct dirent *entrada;

    directorio_raiz = opendir(config_storage.punto_montaje);

    if (directorio_raiz == NULL)
    {
        log_error(logger, "No se pudo abrir el directorio de montaje.");
        return;
    }

    while ((entrada = readdir(directorio_raiz)) != NULL)
    {
        if (strcmp(entrada->d_name, ".") == 0 || strcmp(entrada->d_name, "..") == 0 || strcmp(entrada->d_name, "superblock.config") == 0)
        {
            continue;
        }

        int size_ruta = snprintf(NULL, 0, "%s/%s", config_storage.punto_montaje, entrada->d_name);
        char *ruta = malloc(size_ruta + 1);
        snprintf(ruta, size_ruta + 1, "%s/%s", config_storage.punto_montaje, entrada->d_name);

        if (entrada->d_type == DT_DIR)
        {
            eliminar_directorio_recursivamente(ruta);
        }
        else
        {
            remove(ruta);
        }
        free(ruta);
    }

    closedir(directorio_raiz);

    log_info(logger, "Directorio limpio!");
}

void crear_estructuras() 
{
    log_info(logger, "Creando la estructura de archivos y directorios nativos...");
    int res; 

    res = crear_directorio_y_almacenar_ruta(config_storage.punto_montaje, "physical_blocks", &rutas_storage.ruta_physical_blocks, 0777);
    if (res == -1)
    {
        log_error(logger, "Error al crear el directorio de bloques físicos.");
        exit(EXIT_FAILURE);
    }

    res = crear_directorio_y_almacenar_ruta(config_storage.punto_montaje, "files", &rutas_storage.ruta_files, 0777);
    if (res == -1)
    {
        log_error(logger, "Error al crear el directorio de archivos.");
        exit(EXIT_FAILURE);
    }

    res = crear_archivo_y_almacenar_ruta(config_storage.punto_montaje, "bitmap.bin", &rutas_storage.ruta_bitmap);
    if (res == -1)
    {
        log_error(logger, "Error al crear el archivo de bitmap.");
        exit(EXIT_FAILURE);
    }

    res = crear_archivo_y_almacenar_ruta(config_storage.punto_montaje, "blocks_hash_index.config", &rutas_storage.ruta_blocks_hash_index);
    if (res == -1)
    {
        log_error(logger, "Error al crear el archivo de índice de bloques.");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Estructuras creadas exitosamente.");
}

void cargar_bitmap_en_memoria()
{
    log_info(logger, "Mapeando el bitmap en memoria...");

    FILE *bitmap_file = fopen(rutas_storage.ruta_bitmap, "r+");
    if (bitmap_file == NULL)
    {
        log_error(logger, "Error al abrir el archivo de bitmap.");
        exit(EXIT_FAILURE);
    }

    int fd = fileno(bitmap_file);

    struct stat info_archivo;
    fstat(fd, &info_archivo);
    g_bitmap_size_bytes = info_archivo.st_size;

    g_bitmap_data = mmap(NULL, g_bitmap_size_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    if (g_bitmap_data == MAP_FAILED)
    {
        log_error(logger, "Error al mapear el bitmap en memoria.");
        exit(EXIT_FAILURE);
    }

    fclose(bitmap_file);
}

void inicializar_bitmap()
{
    log_info(logger, "Inicializando el bitmap...");

    FILE *bitmap_file = fopen(rutas_storage.ruta_bitmap, "w+");
    if (bitmap_file == NULL)
    {
        log_error(logger, "Error al abrir el archivo de bitmap.");
        return;
    }

    int file_descriptor_bitmap = fileno(bitmap_file);
    if (!file_descriptor_bitmap)
    {
        log_error(logger, "Error al abrir el archivo de bitmap.");
        fclose(bitmap_file);
        return;
    }

    int bitmap_size_bytes = (int)ceil((double)super_block.blocks_count / 8.0);

    ftruncate(file_descriptor_bitmap, bitmap_size_bytes);

    void *bitmap_data = mmap(NULL, bitmap_size_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, file_descriptor_bitmap, 0);

    if (bitmap_data == MAP_FAILED)
    {
        log_error(logger, "Error al mapear el bitmap en memoria.");
        close(file_descriptor_bitmap);
        return;
    }

    memset(bitmap_data, 0, bitmap_size_bytes);
    t_bitarray *bitarray = bitarray_create_with_mode(bitmap_data, bitmap_size_bytes, LSB_FIRST);
    bitarray_set_bit(bitarray, 0);

    bitarray_destroy(bitarray);

    munmap(bitmap_data, bitmap_size_bytes);
    fclose(bitmap_file);
}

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

void crear_bloques_fisicos()
{
    log_info(logger, "Creando archivos de bloques físicos...");

    int digitos_por_bloque = (super_block.blocks_count > 1) ? (int)ceil(log10(super_block.blocks_count)) : 1;

    for (int i = 0; i < super_block.blocks_count; i++)
    {
        int size_ruta_bloque = snprintf(NULL, 0, "%s/block%0*d.dat", rutas_storage.ruta_physical_blocks, digitos_por_bloque, i);
        char *ruta_bloque = malloc(size_ruta_bloque + 1);
        snprintf(ruta_bloque, size_ruta_bloque + 1, "%s/block%0*d.dat", rutas_storage.ruta_physical_blocks, digitos_por_bloque, i);

        FILE *bloque_físico = fopen(ruta_bloque, "wb");

        if (!bloque_físico)
        {
            log_error(logger, "No se pudo crear el archivo de bloque: %s", ruta_bloque);
            free(ruta_bloque);
            continue;
        }

        int res_truncate = ftruncate(fileno(bloque_físico), super_block.block_size);

        if (res_truncate != 0)
        {
            log_error(logger, "No se pudo establecer el tamaño del bloque: %s", ruta_bloque);
            exit(EXIT_FAILURE);
        }

        fclose(bloque_físico);
        free(ruta_bloque);
    }

    log_info(logger, "Archivos de bloques físicos creados correctamente.");
}

void cargar_filesystem_preexistente()
{
    log_info(logger, "Cargando el File System preexistente...");

    char *path_superblock = string_from_format("%s/superblock.config", config_storage.punto_montaje);
    config_superblock = config_create(path_superblock);
    free(path_superblock);

    super_block.block_size = config_get_int_value(config_superblock, "BLOCK_SIZE");
    super_block.fs_size = config_get_int_value(config_superblock, "FS_SIZE");
    super_block.blocks_count = super_block.fs_size / super_block.block_size;

    int size_physical_blocks = snprintf(NULL, 0, "%s/physical_blocks", config_storage.punto_montaje);
    rutas_storage.ruta_physical_blocks = malloc(size_physical_blocks + 1);
    snprintf(rutas_storage.ruta_physical_blocks, size_physical_blocks + 1, "%s/physical_blocks", config_storage.punto_montaje);

    int size_files = snprintf(NULL, 0, "%s/files", config_storage.punto_montaje);
    rutas_storage.ruta_files = malloc(size_files + 1);
    snprintf(rutas_storage.ruta_files, size_files + 1, "%s/files", config_storage.punto_montaje);

    int size_bitmap = snprintf(NULL, 0, "%s/bitmap.bin", config_storage.punto_montaje);
    rutas_storage.ruta_bitmap = malloc(size_bitmap + 1);
    snprintf(rutas_storage.ruta_bitmap, size_bitmap + 1, "%s/bitmap.bin", config_storage.punto_montaje);

    int size_blocks_hash_index = snprintf(NULL, 0, "%s/blocks_hash_index.config", config_storage.punto_montaje);
    rutas_storage.ruta_blocks_hash_index = malloc(size_blocks_hash_index + 1);
    snprintf(rutas_storage.ruta_blocks_hash_index, size_blocks_hash_index + 1, "%s/blocks_hash_index.config", config_storage.punto_montaje);

    abrir_bitmap_existente();
}

void hashear_bloques()
{
    FILE *hash_index = fopen(rutas_storage.ruta_blocks_hash_index, "w");
    if (!hash_index)
    {
        log_error(logger, "No se pudo abrir blocks_hash_index.config para escritura.");
        return;
    }

    int digitos_por_bloque = (super_block.blocks_count > 1) ? (int)ceil(log10(super_block.blocks_count)) : 1;

    for (int i = 0; i < super_block.blocks_count; i++)
    {
        int size_ruta_bloque = snprintf(NULL, 0, "%s/block%0*d.dat", rutas_storage.ruta_physical_blocks, digitos_por_bloque, i);
        char *ruta_bloque = malloc(size_ruta_bloque + 1);
        snprintf(ruta_bloque, size_ruta_bloque + 1, "%s/block%0*d.dat", rutas_storage.ruta_physical_blocks, digitos_por_bloque, i);

        FILE *bloque_fisico = fopen(ruta_bloque, "rb");
        if (!bloque_fisico)
        {
            log_error(logger, "No se pudo abrir el bloque: %s", ruta_bloque);
            free(ruta_bloque);
            continue;
        }

        fseek(bloque_fisico, 0, SEEK_END);
        long block_size = ftell(bloque_fisico);
        rewind(bloque_fisico);

        void *contenido_bloque = malloc(block_size);
        fread(contenido_bloque, 1, block_size, bloque_fisico);
        fclose(bloque_fisico);

        char *hash_bloque_fisico = crypto_md5(contenido_bloque, block_size);

        fprintf(hash_index, "%s=block%0*d\n", hash_bloque_fisico, digitos_por_bloque, i);

        free(hash_bloque_fisico);
        free(contenido_bloque);
        free(ruta_bloque);
    }

    fclose(hash_index);
    log_info(logger, "Archivo blocks_hash_index.config generado correctamente.");
}

void abrir_bitmap_existente()
{
    log_info(logger, "Abriendo bitmap existente...");
    FILE* bitmap_file = fopen(rutas_storage.ruta_bitmap, "r+");
    if(!bitmap_file)
    {
        log_error(logger, "Error al abrir el archivo de bitmap existente.");
        exit(EXIT_FAILURE);
    }

    int file_descriptor_bitmap = fileno(bitmap_file);
    if(!file_descriptor_bitmap)
    {
        log_error(logger, "Error al obtener el file descriptor del bitmap.");
        fclose(bitmap_file);
        exit(EXIT_FAILURE);
    }

    int bitmap_size_bytes = (int)ceil((double)super_block.blocks_count / 8.0);

    void *bitmap_data = mmap(NULL, bitmap_size_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, file_descriptor_bitmap, 0);
    if (bitmap_data == MAP_FAILED)
    {
        log_error(logger, "Error al mapear el bitmap existente en memoria.");
        close(file_descriptor_bitmap);
        exit(EXIT_FAILURE);
    }
    t_bitarray *bitarray = bitarray_create_with_mode(bitmap_data, bitmap_size_bytes, LSB_FIRST);
    log_info(logger, "Bitmap existente mapeado correctamente.");

    //desmapearlo y cerrarlo aca?
    bitarray_destroy(bitarray);
    munmap(bitmap_data, bitmap_size_bytes);
    fclose(bitmap_file);
    //chusmeemos esto, pongamonos de acuerdo :))
}

static int crear_directorio_y_almacenar_ruta(const char* ruta_absoluta, const char* nombre_directorio, char** destino, mode_t permisos)
{
    *destino = string_from_format("%s/%s", ruta_absoluta, nombre_directorio);
    
    if (*destino == NULL)
        return -1; 

    int respuesta = mkdir(*destino, permisos);
    
    return respuesta; 
}

static int crear_archivo_y_almacenar_ruta(const char* ruta_absoluta, const char* nombre_archivo, char** destino)
{
    *destino = string_from_format("%s/%s", ruta_absoluta, nombre_archivo);

    if (destino == NULL)
        return -1;

    FILE* file = fopen(*destino, "w");
    
    if (file == NULL)
        return -1;

    fclose(file);
    
    return 0;
}

void hashear_bloque_initial_file()
{
    log_info(logger, "Generando hash inicial para el bloque fisico 0...");

    FILE *hash_index = fopen(rutas_storage.ruta_blocks_hash_index, "w");
    if(!hash_index)
    {
        log_error(logger, "No se pudo abrir el blocks_hash_index.config para escritura.");
        return;
    }

    int id_bloque_fisico = 0;
    void *contenido_bloque = malloc(super_block.block_size);
    memset(contenido_bloque, '0', super_block.block_size);

    char *hash_bloque_fisico = crypto_md5(contenido_bloque, super_block.block_size);
    char *nombre_bloque = generar_nombre_bloque(id_bloque_fisico);

    fprintf(hash_index, "%s=%s\n",hash_bloque_fisico, nombre_bloque);

    free(hash_bloque_fisico);
    free(nombre_bloque);
    free(contenido_bloque);

    fclose(hash_index);

    marcar_bloque_cero_ocupado(id_bloque_fisico);

    log_info(logger, "Archivo blocks_hash_index.config inicializado con el bloque fisico 0");

}

void marcar_bloque_cero_ocupado(int bloque_index)
{
    FILE *bitmap_file = fopen(rutas_storage.ruta_bitmap, "r+");
    if (!bitmap_file)
    {
        log_error(logger, "No se pudo abrir el bitmap para marcar el bloque ocupado.");
        return;
    }

    int fd = fileno(bitmap_file);
    int bitmap_size_bytes = (int)ceil((double)super_block.blocks_count / 8.0);

    void *bitmap_data = mmap(NULL, bitmap_size_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (bitmap_data == MAP_FAILED)
    {
        log_error(logger, "Error al mapear el bitmap.");
        fclose(bitmap_file);
        return;
    }

    t_bitarray *bitarray = bitarray_create_with_mode(bitmap_data, bitmap_size_bytes, LSB_FIRST);

    bitarray_set_bit(bitarray, bloque_index);

    //log_info(logger, "bitarray_test_bit(bloque %d) = %d", bloque_index, bitarray_test_bit(bitarray, bloque_index));
    //para verificar que está ocupado.

    msync(bitmap_data, bitmap_size_bytes, MS_SYNC); // sincronizar cambios al archivo
    bitarray_destroy(bitarray);
    munmap(bitmap_data, bitmap_size_bytes);
    fclose(bitmap_file);

    log_info(logger, "Bloque %d marcado como ocupado en el bitmap.", bloque_index);
}