#ifndef SERVIDOR_H_
#define SERVIDOR_H_

#include "estructuras_globales.h"
#include "planificador.h"

void iniciar_servidor_qw();

void* servidor_qw();

void registrar_query_escucha(int socket_query);

void registrar_query_monitor(int socket_monitor);

void* monitorear_conexion_query(void* arg);

void registrar_worker(int socket_worker);


#endif