#ifndef OPERACIONES_FS_H_
#define OPERACIONES_FS_H_
#include "global.h"
#include <commons/string.h>

void manejar_operacion_fs(OperacionFS operacion, char *file_name, char *tag, int bloque_logico, void *data, int size);

#endif