#include "filesystem.h"

t_config* config_superblock;

void inicializarFilesystem()
{
    if (config_storage.fresh_start)
    {
        log_info(logger,"Iniciando el File System desde cero...");

        config_superblock = config_create("superblock.config");


        limpiarDirectorio();

        crearEstructuras();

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
    char ruta[1024];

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

        snprintf (ruta, sizeof(ruta), "%s%s", config_storage.punto_montaje, entrada->d_name);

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

}


void inicializarBitmap()
{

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
    char sub_ruta[1024];


    while ((entrada = readdir(sub_directorio)) != NULL)
    {
        if (strcmp(entrada->d_name, ".") == 0 || strcmp(entrada->d_name, "..") == 0)
        {
            continue;
        }

        snprintf(sub_ruta, sizeof(sub_ruta), "%s%s", path, entrada->d_name);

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