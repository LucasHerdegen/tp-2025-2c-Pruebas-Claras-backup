#ifndef _H_GLOBAL
#define _H_GLOBAL

#include <utils/sockets.h>

typedef struct
{
    uint32_t fs_size;
    uint32_t block_size;
    uint32_t blocks_count;
} SuperBlock;

typedef struct
{
    char *puerto_escucha;
    bool fresh_start;
    char *punto_montaje;
    int retardo_operaciones;
    int retardo_acceso_a_bloque;
    t_log_level log_level;
} ConfigStorage;

typedef struct
{
    int socket;
    int id;
} Worker;

typedef enum
{
    CREAR_FILE,
    TRUNCAR_FILE,
    TAG_FILE,
    COMMIT_TAG,
    ESCRIBIR_BLOQUE,
    LEER_BLOQUE,
    ELIMINAR_TAG
} OperacionFS;

typedef enum
{
    OPERACION_OK,
    FILE_YA_EXISTE,
    FILE_INEXISTENTE,
    TAG_INEXISTENTE,
    ESPACIO_INSUFICIENTE,
    ESCRITURA_NO_PERMITIDA,
    LECTURA_O_ESCRITURA_FUERA_DE_LIMITE,
    ERROR_DESCONOCIDO
} RespuestaOperacionFS;

typedef struct
{
    void *contenido;
    RespuestaOperacionFS res_cod_op;
} RespuestaLecturaFS;

typedef struct
{
    char *ruta_physical_blocks;
    char *ruta_files;
    char *ruta_bitmap;
    char *ruta_blocks_hash_index;
} RutasStorage;

extern ConfigStorage config_storage;
extern SuperBlock super_block;
extern RutasStorage rutas_storage;

extern pthread_mutex_t mutex_filesystem_ops;
extern pthread_mutex_t mutex_workers;

extern t_list *lista_workers;
extern t_log *logger;

extern void *g_bitmap_data;
extern int g_bitmap_size_bytes;

#endif