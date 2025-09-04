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

void* mandar_ejecucion(void* arg);

void gestionar_desconexion_worker(Worker* worker);

void gestionar_desconexion_query(Query* query);

#endif