#ifndef _H_GLOBAL
#define _H_GLOBAL

#include <utils/sockets.h>

typedef struct 
{
    int fs_size;
    int block_size;
    int blocks_count;
} SuperBlock;

typedef struct
{
    int puerto_escucha;
    bool fresh_start;
    char* punto_montaje;
    int retardo_operaciones;
    int retardo_acceso_a_bloque;
    t_log_level log_level;
} ConfigStorage;

typedef struct
{
    char ruta_physical_blocks[1024];
    char ruta_files[1024];
    char ruta_bitmap[1024];
    char ruta_blocks_hash_index[1024];
} RutasStorage;


extern ConfigStorage config_storage;
extern SuperBlock super_block;
extern RutasStorage rutas_storage;


extern t_log* logger; 

#endif