#ifndef ESTRUCTURAS_GLOBALES_
#define ESTRUCTURAS_GLOBALES_

#include "../../utils/src/utils/sockets.h"

typedef struct
{
    char* puerto_query;
    char* puerto_worker;
    char* algoritmo_planificacion;
    int tiempo_aging;
    t_log_level log_level;
} t_config_master;

extern t_config* config;
extern t_log* logger;
extern t_config_master config_master;

#endif