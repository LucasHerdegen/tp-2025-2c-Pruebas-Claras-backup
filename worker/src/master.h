#ifndef MASTER_H_
#define MASTER_H_

#include "globales.h"
#include "memory.h"

typedef enum
{
    CREATE_FILE,
    TRUNCATE_FILE,
    WRITE_FILE,
    READ_FILE,
    TAG_FILE,
    COMMIT_FILE,
    FLUSH_FILE,
    DELETE_FILE,
    END_FILE
} TipoInstruccion;

typedef struct
{
    TipoInstruccion tipo_instruccion;
    char* archivo;
    char* tag;
    uint32_t tamanio;
    uint32_t dir_base;
    char* contenido;
    char* archivo_destino;
    char* tag_destino;
} Instruccion;

char* fetchear_proxima_instruccion(char* path, uint32_t pc);

Instruccion decode(char*);

void execute(Instruccion);

void iniciar_interrupt();

void* registrar_interrupciones();

void manejar_master();

void manejar_ejecucion(char* path, uint32_t qid, uint32_t pc);

char* format_path(char *path, char *file_name);

Instruccion inicializar_intruccion();

TipoInstruccion convert_string_to_tipoInstruccion(char* cadena);

char* convert_tipoInstruccion_to_string(TipoInstruccion);

char** parsear_cadena(const char* cadena, const char* delimitador, int* cantidad_tokens);

void liberar_tokens(char** tokens);

#endif