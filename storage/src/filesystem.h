#ifndef FILESYSTEM_H_
#define FILESYSTEM_H_
#include "global.h"
#include "operaciones_fs.h"

void inicializarFilesystem();

void limpiarDirectorio();

void crearEstructuras();

void inicializarBitmap();

void eliminarDirectorioRecursivamente(const char *path);

void crearBloquesFisicos();

#endif