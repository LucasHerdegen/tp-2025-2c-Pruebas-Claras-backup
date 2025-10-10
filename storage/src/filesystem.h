#ifndef FILESYSTEM_H_
#define FILESYSTEM_H_
#include "global.h"
#include "operaciones_fs.h"
#include "operaciones_fs_helper.h"

void inicializar_filesystem();

void limpiar_directorio();

void crear_estructuras();

void inicializar_bitmap();

void cargar_bitmap_en_memoria();

void eliminar_directorio_recursivamente(const char *path);

void crear_bloques_fisicos();

void cargar_filesystem_preexistente();

void hashear_bloques();

void abrir_bitmap_existente();

void hashear_bloque_initial_file();

void marcar_bloque_cero_ocupado(int bloque_index);

#endif