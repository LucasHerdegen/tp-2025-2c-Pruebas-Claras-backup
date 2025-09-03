#ifndef QUERY_HANDLER_H_
#define QUERY_HANDLER_H_

#include "estructuras_globales.h"

void iniciar_servidor_query();

void* servidor_query();

void registrar_query(int socket_query);

#endif