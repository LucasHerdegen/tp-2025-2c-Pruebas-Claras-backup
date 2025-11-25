#ifndef SERVIDOR_H_
#define SERVIDOR_H_

#include "estructuras_globales.h"
#include "planificador.h"

/**
 * @brief Levanta el hilo principal del servidor que escucha nuevas conexiones.
 * Detacha el hilo para que corra en segundo plano.
 */
void iniciar_servidor_qw();

/**
 * @brief Función principal del hilo servidor.
 * Acepta conexiones entrantes y delega el handshake según el cliente (Worker o Query Control).
 * @return NULL
 */
void* servidor_qw(void*);

/**
 * @brief Gestiona el handshake inicial de un Query Control (canal de escucha).
 * Crea la estructura Query, la agrega a READY y loguea la conexión.
 * * @param socket_query Socket del cliente Query Control.
 */
void registrar_query_escucha(int socket_query);

/**
 * @brief Gestiona la conexión del canal de monitoreo de un Query Control.
 * Asocia el socket a una Query existente en READY y lanza el hilo de monitoreo.
 * * @param socket_monitor Socket de monitoreo del Query Control.
 */
void registrar_query_monitor(int socket_monitor);

/**
 * @brief Hilo que monitorea la conexión de un Query Control mediante MSG_PEEK.
 * Detecta si el cliente se desconecta abruptamente para liberar recursos.
 * * @param arg Puntero a estructura MonitorArg con el socket y el QID.
 * @return NULL
 */
void* monitorear_conexion_query(void* arg);

/**
 * @brief Gestiona el handshake inicial de un Worker (canal de escucha).
 * Crea la estructura Worker, la agrega a la lista global y habilita un recurso en el semáforo.
 * * @param socket_worker Socket del Worker (canal escucha).
 */
void registrar_worker_escucha(int socket_worker);

/**
 * @brief Gestiona la conexión del canal de interrupción de un Worker.
 * Asocia el socket recibido a un Worker ya existente.
 * * @param socket_worker Socket del Worker (canal interrupt).
 */
void registrar_worker_interrupt(int socket_worker);


#endif