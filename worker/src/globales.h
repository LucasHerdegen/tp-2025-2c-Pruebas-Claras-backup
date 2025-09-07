#ifndef GLOBALES_H_
#define GLOBALES_H_

#include "../../utils/src/utils/sockets.h"

typedef struct 
{
    char* ip_master;
    char* puerto_master;
    char* ip_storage;
    char* puerto_storage;
    int tam_memoria;
    int retardo_memoria;
    char* algoritmo_reemplazo;
    char* path_scripts;
    t_log_level level;
} ConfigWorker;

typedef enum
{
    CREATE_FILE,
    TRUNCATE_FILE,
    WRITE_FILE,
    READ_FILE,
    TAG_FILE,
    COMMIT_FILE,
    FLUSH_FILE,
    DELETE_FILE,
    END_FILE
} Instruciones;

extern t_log* logger;
extern t_config* config;
extern ConfigWorker config_worker;
extern int socket_master;
extern int socket_storage;


#endif