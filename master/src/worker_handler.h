#ifndef WORKER_HANDLER_H_
#define WORKER_HANDLER_H_

#include "estructuras_globales.h"

void* servidor_worker();

void registrar_worker(int socket_worker);

#endif