#ifndef FILESYSTEM_H_
#define FILESYSTEM_H_
#include "global.h"

void inicializarFilesystem();

void limpiarDirectorio();

void crearEstructuras();

void inicializarBitmap();

void crearInitialFile();

void eliminarDirectorioRecursivamente(const char* path);

void crearBloquesFisicos();

#endif