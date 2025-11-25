#ifndef GLOBALES_H_
#define GLOBALES_H_

#include "../../utils/src/utils/sockets.h"

typedef struct 
{
    char* ip_master;
    char* puerto_master;
    char* ip_storage;
    char* puerto_storage;
    int tam_memoria;
    int retardo_memoria;
    char* algoritmo_reemplazo;
    char* path_scripts;
    t_log_level level;
} ConfigWorker;

extern t_log* logger;
extern t_config* config;
extern ConfigWorker config_worker;

extern int socket_master_escucha;
extern int socket_master_interrupt;
extern int socket_storage;

extern uint32_t tam_pagina;
extern char* motivo_finalizacion;

_Atomic extern bool hay_que_ejecutar;
_Atomic extern bool hay_interrupcion;
_Atomic extern bool end;

/**
 * @brief Concatena un path base con un nombre de archivo.
 *
 * @param path Ruta base del directorio.
 * @param file_name Nombre del archivo.
 * @return char* Nueva cadena con la ruta completa (debe ser liberada con free).
 */
char* format_path(char *path, char *file_name);

/**
 * @brief Divide una cadena en tokens basándose en un delimitador.
 *
 * @param cadena Cadena original a parsear.
 * @param delimitador Carácter o cadena usada como separador.
 * @param cantidad_tokens Puntero donde se almacenará la cantidad de tokens encontrados.
 * @return char** Array de strings con los tokens (terminado en NULL).
 */
char** parsear_cadena(const char* cadena, const char* delimitador, int* cantidad_tokens);

/**
 * @brief Libera la memoria asignada a un array de tokens.
 *
 * Libera tanto las strings individuales como el array contenedor.
 *
 * @param tokens Array de strings generado por parsear_cadena.
 */
void liberar_tokens(char** tokens);

#endif