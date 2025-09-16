#ifndef OPERACIONES_FS_H_
#define OPERACIONES_FS_H_
#include "global.h"
#include <commons/string.h>
#include "metadata_handler.h"
#include "operaciones_fs_helper.h"

RespuestaOperacionFS crear_file(char *file_name, char *initial_tag); 
RespuestaOperacionFS truncar_archivo(char *file_name, char *tag, int new_size);
RespuestaOperacionFS tag_file(); 
RespuestaOperacionFS commit_tag(char *file_name, char *tag); 
RespuestaOperacionFS escribir_bloque(char *file_name, char *tag, void *data); 
RespuestaOperacionFS leer_bloque(char *file_name, char *tag, int bloque_logico);
RespuestaOperacionFS eliminar_tag(char *file_name, char *tag);



#endif