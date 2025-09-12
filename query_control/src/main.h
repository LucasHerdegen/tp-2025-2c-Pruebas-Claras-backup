#ifndef MAIN_H_
#define MAIN_H_

#include "../../utils/src/utils/sockets.h"

typedef struct 
{
    char* ip_master;
    char* puerto_master;
    t_log_level level;
} t_config_query;


extern t_log* logger;
extern t_config* config;
extern t_config_query config_query;

void iniciar_query(char* config_file);

void terminar_query(int socket_datos, int socket_monitor, char* config_file, char* query_file);

#endif