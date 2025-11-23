#ifndef INSTRUCTION_CYCLE_H
#define INSTRUCTION_CYCLE_H

#include "globales.h"

typedef enum
{
    CREATE_FILE,
    TRUNCATE_FILE,
    WRITE_FILE,
    READ_FILE,
    TAG_FILE,
    COMMIT_FILE,
    FLUSH_FILE,
    DELETE_FILE,
    END_FILE
} TipoInstruccion;

typedef struct
{
    TipoInstruccion tipo_instruccion;
    char* archivo;
    char* tag;
    uint32_t tamanio;
    uint32_t dir_base;
    char* contenido;
    char* archivo_destino;
    char* tag_destino;
} Instruccion;

/**
 * @brief Lee la instrucción correspondiente al Program Counter (PC) actual.
 *
 * Abre el archivo de script, avanza hasta la línea indicada por el PC
 * y devuelve el contenido de esa línea.
 *
 * @param path Nombre del archivo de script.
 * @param pc Número de línea a leer.
 * @return char* Cadena con la instrucción leída.
 */
char* fetchear_proxima_instruccion(char* path, uint32_t pc);

/**
 * @brief Parsea una línea de texto y la convierte en una estructura Instruccion.
 *
 * Identifica el tipo de operación y extrae sus parámetros.
 *
 * @param linea Cadena de texto con la instrucción cruda.
 * @return Instruccion Estructura con los datos parseados.
 */
Instruccion decode(char* linea);

/**
 * @brief Ejecuta la lógica asociada a una instrucción decodificada.
 *
 * Realiza las llamadas necesarias a Memoria o Storage y envía respuestas.
 *
 * @param inst Estructura con la instrucción a ejecutar.
 * @param qid ID de la Query en ejecución (para logs).
 */
void execute(Instruccion inst, uint32_t qid);

/**
 * @brief Crea una estructura Instruccion vacía/nula.
 *
 * @return Instruccion Estructura inicializada con valores por defecto.
 */
Instruccion inicializar_intruccion();

/**
 * @brief Convierte una cadena de texto al enum TipoInstruccion correspondiente.
 *
 * @param cadena Nombre de la instrucción (ej: "WRITE").
 * @return TipoInstruccion Valor del enum correspondiente.
 */
TipoInstruccion convert_string_to_tipoInstruccion(char* cadena);

/**
 * @brief Convierte un enum TipoInstruccion a su representación en string.
 *
 * @param tipoDeIntruccion Valor del enum.
 * @return char* Nombre de la instrucción.
 */
char* convert_tipoInstruccion_to_string(TipoInstruccion tipoDeIntruccion);

/**
 * @brief Libera la memoria dinámica dentro de una estructura Instruccion.
 *
 * @param inst Puntero a la estructura a destruir.
 */
void destruir_instruccion(Instruccion* inst);

#endif