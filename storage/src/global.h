#ifndef _H_GLOBAL
#define _H_GLOBAL

#include <utils/sockets.h>

typedef struct 
{
    int fs_size;
    int block_size; 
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

extern ConfigStorage config_storage;
extern SuperBlock super_block;  

extern t_log* logger; 

#endif