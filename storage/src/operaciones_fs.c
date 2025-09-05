#include "operaciones_fs.h"

void crear_file(char *file_name, char *initial_tag)
{
    log_info(logger, "Creando archivo: %s con etiqueta inicial: %s", file_name, initial_tag);
}

void truncar_archivo(int size)
{
}

void tag_file()
{
}

void commit_tag(char *file_name, char *tag)
{
}

void escribir_bloque(char *file_name, char *tag, void *data)
{
}

void leer_bloque(char *file_name, char *tag, int bloque_logico)
{
}

void eliminar_tag(char *file_name, char *tag)
{
}