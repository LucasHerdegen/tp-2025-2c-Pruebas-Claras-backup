#ifndef PLANIFICADOR_H_
#define PLANIFICADOR_H_

#include "estructuras_globales.h"

void iniciar_planificador();

void* planificador_fifo();

void* planificador_prioridades();

#endif