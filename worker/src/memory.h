#ifndef MEMORY_H_
#define MEMORY_H_

#include "globales.h"

#define FREE_FRAME_NOT_FOUND -1
#define NOT_ENOUGH_MEMORY -2
#define MEMORY_INCONSISTENCY -3
#define FILE_NOT_FOUND -4

typedef uint8_t byte; 

typedef struct 
{
    bool uso; 
    bool modificado; 
    bool presencia; 
    byte* frame;
} Page;

typedef struct 
{
    char* file;
    char* tag;
    int size; 
    Page* paginas; 
} FileTag; // file -> nombre de archivo. tag -> 


void iniciar_memoria_interna();

byte* get_frame(int frame);

byte* get_address(int frame_num);

FileTag* get_filetag(const char* file, const char* tag);

void* search_free_frame ();

int crear_filetag(char* file, char* tag, double size);

void destruir_memoria_interna();

void write_file(const char* file, const char* tag, uint32_t dir_base, void* contenido);

#endif