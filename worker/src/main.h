#ifndef MAIN_H_
#define MAIN_H_

#include "globales.h"
#include "master.h"
#include "memory.h"

/**
 * @brief Inicializa la configuración y el logger del módulo Worker.
 *
 * Lee el archivo de configuración, carga las variables globales necesarias
 * y crea el archivo de log para registrar la actividad del proceso.
 *
 * @param config_file Ruta al archivo de configuración.
 */
void iniciar_worker(char* config_file);

/**
 * @brief Establece las conexiones con los módulos externos (Master y Storage).
 *
 * Realiza el handshake inicial con el Storage para obtener el tamaño de página
 * y conecta los sockets de escucha e interrupción con el Master.
 *
 * @param id Identificador único del Worker recibido por parámetro.
 */
void iniciar_conexiones(uint32_t id);


#endif