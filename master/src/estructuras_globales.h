#ifndef ESTRUCTURAS_GLOBALES_H_
#define ESTRUCTURAS_GLOBALES_H_

#include "../../utils/src/utils/sockets.h"

typedef struct
{
    char* puerto_query;
    char* puerto_worker;
    char* algoritmo_planificacion;
    int tiempo_aging;
    t_log_level log_level;
} t_config_master;

typedef enum 
{
    READY,
    EXEC,
    EXIT
} Estado;


typedef struct
{
    uint32_t qid;
    Estado estado;
} Query;

extern t_config* config;
extern t_log* logger;
extern t_config_master config_master;
extern uint32_t qid_global;

#endif