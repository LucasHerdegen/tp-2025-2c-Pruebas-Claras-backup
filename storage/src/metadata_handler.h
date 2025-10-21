#ifndef METADATA_HANDLER_H_
#define METADATA_HANDLER_H_
#include "global.h"

typedef enum
{
    WORK_IN_PROGRESS,
    COMMITED
} ESTADO_FILE;

typedef struct
{
    int tamanio;
    ESTADO_FILE estado;
    t_list *bloques;
} METADATA;

void destruir_metadata(METADATA *metadata);
char *generar_path_metadata(char *nombre_file, char *tag);
void escribir_metadata(char *nombre_file, char *tag, METADATA *metadata);
METADATA *cargar_metadata(char *nombre_file, char *tag);

#endif /* METADATA_HANDLER_H_ */
