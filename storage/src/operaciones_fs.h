#ifndef OPERACIONES_FS_H_
#define OPERACIONES_FS_H_

#include "global.h"
#include <commons/string.h>
#include "metadata_handler.h"
#include "operaciones_fs_helper.h"

RespuestaOperacionFS crear_file(char *file_name, char *initial_tag);
RespuestaOperacionFS truncar_archivo(char *file_name, char *tag, uint32_t new_size, uint32_t query_id);
RespuestaOperacionFS tag_file(char *file_origen, char *tag_origen, char *file_destino, char *tag_destino, uint32_t query_id);
RespuestaOperacionFS commit_tag(char *file_name, char *tag, uint32_t query_id);
RespuestaOperacionFS escribir_bloque(char *file_name, char *tag, void *data, int bloque_logico, uint32_t query_id);
RespuestaLecturaFS leer_bloque(char *file_name, char *tag, int bloque_logico);
RespuestaOperacionFS eliminar_tag(char *file_name, char *tag, uint32_t query_id);

#endif