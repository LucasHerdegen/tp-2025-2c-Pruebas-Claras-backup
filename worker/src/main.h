#ifndef MAIN_H_
#define MAIN_H_

#include "globales.h"
#include "ejecucion.h"

void iniciar_worker(char* config_file);

void iniciar_conexiones(uint32_t id);

uint32_t pedir_tam_bloque(uint32_t id);


#endif
