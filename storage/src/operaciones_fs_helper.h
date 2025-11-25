#ifndef OPERACIONES_FS_HELPER_H_
#define OPERACIONES_FS_HELPER_H_

#include "global.h"
#include "metadata_handler.h"
#include <math.h>
#include <commons/config.h>
#include <commons/string.h>
#include <commons/bitarray.h>

void eliminar_directorio_recursivamente(const char *path);

int count_bloques_fisicos_libres();

char *generar_path_bloque_fisico(int id_bloque_fisico);

char *generar_path_bloque_logico(char *nombre_file, char *tag, int id_bloque_logico);

void liberar_bloque_en_bitmap(uint32_t query_id, int id_bloque);

void marcar_bloque_ocupado_en_bitmap(uint32_t query_id, int id_bloque);

int buscar_bloque_libre_en_bitmap();

bool escribir_bloque_fisico(char *path_bloque_fisico, void *data);

bool existe_file_tag(char *file_name, char *tag);

int obtener_id_bloque_del_config(t_config *config, char *hash);

void *leer_contenido_bloque_fisico(int id_bloque_fisico);

char *generar_nombre_bloque(int id_bloque_fisico);

void agregar_linea_al_indice_en_disco(char *hash, char *nombre_bloque);

int copiar_archivo(const char *origen, const char *destino);

void obtener_info_filetag(char *file_name, char *tag, bool *existe, uint32_t *size);

pthread_mutex_t *obtener_mutex_de_file_tag(char *file_name, char *tag);

#endif