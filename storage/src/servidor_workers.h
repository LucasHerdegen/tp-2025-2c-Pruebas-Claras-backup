#ifndef SERVIDOR_WORKERS_H
#define SERVIDOR_WORKERS_H

#include "main.h"

void lanzar_servidor_workers();
static void enviar_tam_bloque(int worker_socket);
static void *handle_conexion_worker(void *arg);
static void *servidor_workers(void *args);
static Worker *buscar_o_crear_worker(int id, int socket);
static void handle_operaciones_worker(Worker *worker);

#endif // SERVIDOR_WORKERS_H