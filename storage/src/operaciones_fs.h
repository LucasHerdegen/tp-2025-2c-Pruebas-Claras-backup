#ifndef OPERACIONES_FS_H_
#define OPERACIONES_FS_H_
#include "global.h"
#include <commons/string.h>
#include "metadata_handler.h"
#include "operaciones_fs_helper.h"

RespuestaOperacionFS manejar_operacion_fs(OperacionFS operacion, char *file_name, char *tag, int bloque_logico, void *data, int size);

#endif