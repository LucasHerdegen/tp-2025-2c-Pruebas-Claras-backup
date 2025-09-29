#ifndef ESTRUCTURAS_GLOBALES_H_
#define ESTRUCTURAS_GLOBALES_H_

#include "../../utils/src/utils/sockets.h"

typedef struct
{
    char* algoritmo_planificacion;
    int tiempo_aging;
    t_log_level log_level;
    char* puerto_escucha;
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
    int socket_escucha;
    int socket_monitor;
    uint32_t prioridad;
    uint32_t pc;
    t_temporal* tiempo_espera;
    char* path;
    bool liberado;
} Query;

typedef struct
{
    int socket_monitor;
    uint32_t qid;
} MonitorArg;


typedef struct 
{
    bool ocupado;
    int socket_escucha;
    int socket_interrupt;
    uint32_t id;
    Query* query_asociada;
} Worker;

extern t_config* config;
extern t_log* logger;
extern t_config_master config_master;
extern uint32_t qid_global;

extern t_list* lista_ready;
extern t_list* lista_exec;
extern t_list* lista_exit;
extern t_list* lista_workers;

extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_exit;
extern pthread_mutex_t mutex_workers;

Query* buscar_query_por_qid(uint32_t qid, int* idx);
Worker* buscar_worker_por_id(uint32_t id);

#endif