#ifndef MAIN_H_
#define MAIN_H_

#include "estructuras_globales.h"
#include "planificador.h"
#include "servidor.h"

/**
 * @brief Inicializa el módulo Master.
 * Lee el archivo de configuración, crea el logger, inicializa las listas globales,
 * los semáforos y los mutex.
 * * @param config_file Ruta al archivo de configuración.
 */
void iniciar_master(char* config_file);

#endif