#ifndef EJECUCION_H_
#define EJECUCION_H_

#include "globales.h"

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
    /* data */
} Instruccion;


void manejar_ejecucion(char* path, uint32_t qid, uint32_t pc);

char* fetchear_proxima_instruccion(char* path, uint32_t pc);

Instruccion decode(char*);

void execute(Instruccion);


#endif