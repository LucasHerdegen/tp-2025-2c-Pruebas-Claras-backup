#ifndef MAIN_H_
#define MAIN_H_

#include "globales.h"
#include "master.h"
#include "memory.h"

void iniciar_worker(char* config_file);

void iniciar_conexiones(uint32_t id);


#endif