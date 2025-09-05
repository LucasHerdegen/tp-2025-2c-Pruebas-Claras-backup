#include "filesystem.h"

t_config* config_superblock;
RutasStorage rutas_storage;
SuperBlock super_block;

void inicializarFilesystem()
{
    if (config_storage.fresh_start)
    {
        log_info(logger,"Iniciando el File System desde cero...");

        config_superblock = config_create("superblock.config");
        super_block.block_size = config_get_int_value(config_superblock, "BLOCK_SIZE");
        super_block.fs_size = config_get_int_value(config_superblock, "FS_SIZE");

        limpiarDirectorio();

        crearEstructuras();

        crearBloquesFisicos();

        inicializarBitmap();
        
        crearInitialFile();

    } else {
        log_info(logger, "Cargando el File System preexistente...");
    }

}


void limpiarDirectorio()
{
    log_info(logger, "Limpiando el directorio de montaje...");

    DIR* directorio_raiz;
    struct dirent* entrada;

    directorio_raiz = opendir(config_storage.punto_montaje);

    if(directorio_raiz == NULL)
    {
        log_error (logger, "No se pudo abrir el directorio de montaje.");
        return;
    }

    while ((entrada = readdir(directorio_raiz)) != NULL)
    {
        if (strcmp(entrada->d_name, ".") == 0 || strcmp(entrada->d_name, "..") == 0 || strcmp(entrada->d_name, "superblock.config") == 0)
        {
            continue;
        }

        int size_ruta = snprintf(NULL, 0, "%s/%s",config_storage.punto_montaje, entrada->d_name);
        char* ruta = malloc(size_ruta + 1);
        snprintf (ruta, size_ruta + 1, "%s/%s", config_storage.punto_montaje, entrada->d_name);

        if (entrada->d_type == DT_DIR)
        {
            eliminarDirectorioRecursivamente(ruta);
        } else {
            remove(ruta);
        }

    }
    
    closedir(directorio_raiz);

    log_info(logger, "Directorio limpio!");

}


void crearEstructuras()
{
    log_info(logger, "Creando la estructura de archivos y directorios nativos...");

    int size_physical_blocks = snprintf(NULL, 0, "%s/physical_blocks", config_storage.punto_montaje);
    rutas_storage.ruta_physical_blocks = malloc(size_physical_blocks + 1);
    snprintf(rutas_storage.ruta_physical_blocks, size_physical_blocks + 1, "%s/physical_blocks", config_storage.punto_montaje);
    
    int size_files = snprintf(NULL, 0, "%s/files", config_storage.punto_montaje);
    rutas_storage.ruta_files = malloc(size_files + 1);
    snprintf(rutas_storage.ruta_files, size_files + 1, "%s/files", config_storage.punto_montaje);
    
    int size_bitmap = snprintf(NULL, 0, "%s/bitmap.bin",config_storage.punto_montaje);
    rutas_storage.ruta_bitmap = malloc(size_bitmap + 1);
    snprintf(rutas_storage.ruta_bitmap, size_bitmap + 1, "%s/bitmap.bin", config_storage.punto_montaje);
    
    int size_blocks_hash_index = snprintf(NULL, 0, "%s/blocks_hash_index.config", config_storage.punto_montaje);
    rutas_storage.ruta_blocks_hash_index = malloc(size_blocks_hash_index + 1);
    snprintf(rutas_storage.ruta_blocks_hash_index, size_blocks_hash_index + 1, "%s/blocks_hash_index.config", config_storage.punto_montaje);

    mkdir(rutas_storage.ruta_physical_blocks, 0777);
    mkdir(rutas_storage.ruta_files, 0777);

    FILE* bitmap_file = fopen(rutas_storage.ruta_bitmap, "w");
    fclose(bitmap_file);

    FILE* blocks_hash_file = fopen(rutas_storage.ruta_blocks_hash_index, "w");
    fclose(blocks_hash_file);

}


void inicializarBitmap()
{
    log_info(logger, "Inicializando el bitmap...");

    FILE* bitmap_file = fopen(rutas_storage.ruta_bitmap, "w+");
    if (bitmap_file == NULL)
    {
        log_error(logger, "Error al abrir el archivo de bitmap.");
        return;
    }

    int file_descriptor_bitmap = fileno(bitmap_file);
    if (file_descriptor_bitmap == -1)
    {
        log_error(logger, "Error al abrir el archivo de bitmap.");
        fclose(bitmap_file);
        return;
    }

    
    int bitmap_size_bytes = super_block.blocks_count/8;

    ftruncate(file_descriptor_bitmap,bitmap_size_bytes);

    void* bitmap_data = mmap(NULL, bitmap_size_bytes, PROT_READ | PROT_WRITE, MAP_SHARED, file_descriptor_bitmap, 0);
    
    if (bitmap_data == MAP_FAILED)
    {
        log_error(logger, "Error al mapear el bitmap en memoria.");
        close(file_descriptor_bitmap);
        return;
    }
    
    memset(bitmap_data, 0, bitmap_size_bytes);
    t_bitarray* bitarray = bitarray_create_with_mode(bitmap_data, bitmap_size_bytes, LSB_FIRST);
    bitarray_set_bit(bitarray, 0);

    bitarray_destroy(bitarray);

    munmap(bitmap_data, bitmap_size_bytes);
    fclose(bitmap_file);
}


void crearInitialFile()
{

}


void eliminarDirectorioRecursivamente(const char* path)
{
    DIR* sub_directorio = opendir(path);
    if (sub_directorio == NULL)
    {
        return;
    }

    struct dirent* entrada;

    while ((entrada = readdir(sub_directorio)) != NULL)
    {
        if (strcmp(entrada->d_name, ".") == 0 || strcmp(entrada->d_name, "..") == 0)
        {
            continue;
        }

        int size_sub_ruta = snprintf(NULL, 0, "%s/%s", path, entrada->d_name);
        char* sub_ruta = malloc(size_sub_ruta + 1);
        snprintf(sub_ruta, size_sub_ruta + 1, "%s/%s", path, entrada->d_name);

        if (entrada->d_type == DT_DIR)
        {
            eliminarDirectorioRecursivamente(sub_ruta);
        } else {
            remove(sub_ruta);
        }

    }
    
    closedir(sub_directorio);

    rmdir(path);
    
}


void crearBloquesFisicos()
{
    log_info(logger, "Creando archivos de bloques físicos...");

    int digitos_por_bloque = (super_block.blocks_count > 1) ? (int)ceil(log10(super_block.blocks_count)) : 1;

    for (int i = 0; i < super_block.blocks_count ; i++)
    {
        int size_ruta_bloque = snprintf(NULL, 0, "%s/block%0d.dat", rutas_storage.ruta_physical_blocks, digitos_por_bloque,i);
        char* ruta_bloque = malloc(size_ruta_bloque + 1);
        snprintf(ruta_bloque, size_ruta_bloque + 1,"%s/block%0*d.dat", rutas_storage.ruta_physical_blocks, digitos_por_bloque, i);

        FILE* bloque_físico = fopen(ruta_bloque, "wb");
        
        if (!bloque_físico)
        {
            log_error(logger, "No se pudo crear el archivo de bloque: %s", ruta_bloque);
            free(ruta_bloque);
            continue;
        }
        
        ftruncate(fileno(bloque_físico), super_block.block_size);
        fclose(bloque_físico);
        free(ruta_bloque);
    }

    log_info(logger, "Archivos de bloques físicos creados correctamente.");
}