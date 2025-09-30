#ifndef PLANIFICADOR_H_
#define PLANIFICADOR_H_

#include "estructuras_globales.h"

typedef struct 
{
    Worker* worker;
    Query* query;
} Ejecucion;

void iniciar_planificador();

void* planificador_fifo();

void* planificador_prioridades();

Worker* buscar_worker_libre();

void* gestionar_ejecucion(void* arg);

void gestionar_desconexion_worker(Worker*);

void gestionar_desconexion_query(Query* query, bool estaba_en_worker);

void liberar_query(Query*);

void liberar_worker(Worker*);

void desocupar_worker(Worker*);

void avisar_desconexion_query(int socket_query);

Query* seleccionar_query_prioridades();

void* comparador_prioridades(void* a, void* b);

Worker* buscar_worker_por_query(Query*);

void* aging_monitor(void*);

#endif