#ifndef MAIN
#define MAIN

#include "global.h"
#include "filesystem.h"


static void inicializar_config(int puerto_escucha, bool fresh_start, char* punto_montaje, int retardo_operaciones, int retardo_acceso_bloque, t_log_level log_level);
static void destruir_config();

#endif