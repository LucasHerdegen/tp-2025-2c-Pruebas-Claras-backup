#ifndef OPERACIONES_FS_HELPER_H_
#define OPERACIONES_FS_HELPER_H_

#include "global.h"
#include <math.h>
#include <commons/string.h>
#include <commons/bitarray.h>

char *generar_path_bloque_fisico(int id_bloque_fisico);
char *generar_path_bloque_logico(char *nombre_file, char *tag, int id_bloque_logico);
void liberar_bloque_en_bitmap(int id_bloque);

#endif