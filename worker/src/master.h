#ifndef MASTER_H_
#define MASTER_H_

#include "globales.h"
#include "memory.h"
#include "instruction_cycle.h"

/**
 * @brief Inicia el hilo encargado de escuchar interrupciones del Master.
 *
 * Crea un hilo separado (detached) que ejecuta la función `registrar_interrupciones`.
 */
void iniciar_interrupt();

/**
 * @brief Función del hilo que espera mensajes de interrupción.
 *
 * Escucha en el socket de interrupción mensajes de desalojo o desconexión
 * y actualiza la bandera global `hay_interrupcion`.
 *
 * @param arg Argumento del hilo (no utilizado).
 * @return NULL
 */
void* registrar_interrupciones(void* arg);

/**
 * @brief Bucle principal de escucha de peticiones del Master.
 *
 * Espera instrucciones de ejecución (EXEC) en el socket de escucha.
 * Al recibir una query, delega el control a `manejar_ejecucion`.
 */
void manejar_master();

/**
 * @brief Controla el ciclo de vida de la ejecución de una Query.
 *
 * Realiza el ciclo Fetch-Decode-Execute instrucción por instrucción
 * hasta que la query finaliza o es desalojada.
 *
 * @param path Nombre del archivo de script de la query.
 * @param qid ID único de la Query.
 * @param pc Program Counter inicial (línea desde donde empezar).
 */
void manejar_ejecucion(char* path, uint32_t qid, uint32_t pc);

#endif