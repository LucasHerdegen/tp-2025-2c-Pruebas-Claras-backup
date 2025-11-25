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
    NEW,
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
    sem_t sem_sync_desalojo;
} Worker;

extern t_config* config;
extern t_log* logger;
extern t_config_master config_master;
extern _Atomic uint32_t qid_global;

extern t_list* lista_new;
extern t_list* lista_ready;
extern t_list* lista_exec;
extern t_list* lista_exit;
extern t_list* lista_workers;


extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_exit;
extern pthread_mutex_t mutex_workers;

extern sem_t sem_cantidad_ready;
extern sem_t sem_cantidad_workers;

/**
 * @brief Busca una Query por su ID en las listas READY, EXEC y EXIT (en ese orden).
 * Utiliza mutex internamente para cada lista.
 * @param qid ID de la Query a buscar.
 * @param idx Puntero opcional para guardar el índice en la lista donde se encontró (puede ser NULL).
 * @return Query* Puntero a la estructura Query o NULL si no existe.
 */
Query* buscar_query_por_qid(uint32_t qid, int* idx);

/**
 * @brief Busca un Worker conectado por su ID en la lista global de workers.
 * Utiliza el mutex de workers.
 * @param id ID del Worker a buscar.
 * @return Worker* Puntero a la estructura Worker o NULL si no se encuentra.
 */
Worker* buscar_worker_por_id(uint32_t id);

#endif