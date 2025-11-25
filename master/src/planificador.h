#ifndef PLANIFICADOR_H_
#define PLANIFICADOR_H_

#include "estructuras_globales.h"

typedef struct 
{
    Worker* worker;
    Query* query;
} Ejecucion;

/// @brief Crea el hilo del planificador correspondiente al algoritmo configurado (FIFO o PRIORIDADES).
void iniciar_planificador();

/// @brief Hilo principal de planificación FIFO. Asigna Queries a Workers por orden de llegada.
/// @return NULL
void* planificador_fifo(void*);

/** * @brief Hilo principal de planificación por Prioridades.
 * Selecciona la Query de mayor prioridad y gestiona desalojos si es necesario.
 * @return NULL
 */
void* planificador_prioridades(void*);

/**
 * @brief Busca el primer Worker que no esté ocupado en la lista global.
 * @return Worker* Puntero al worker libre o NULL si todos están ocupados.
 */
Worker* buscar_worker_libre();

/**
 * @brief Hilo gestor de una ejecución particular.
 * Se encarga de enviar la Query al Worker y esperar su finalización, error o desalojo.
 * * @param arg Puntero a estructura Ejecucion (Worker + Query). Se libera dentro de la función.
 * @return NULL
 */
void* gestionar_ejecucion(void* arg);

/**
 * @brief Maneja la desconexión de un Worker.
 * Lo elimina de la lista, libera memoria y, si estaba ejecutando algo, replanifica o cancela la Query.
 * * @param worker Puntero al Worker a desconectar.
 */
void gestionar_desconexion_worker(Worker* worker);

/**
 * @brief Maneja la finalización o cancelación de una Query.
 * Elimina la Query de las listas (Ready/Exec), notifica al Worker si corresponde y libera memoria.
 * * @param query Puntero a la Query.
 * @param notifico_a_query Bool indicando si se debe enviar mensaje de finalización al socket del Query Control.
 */
void gestionar_desconexion_query(Query* query, bool notifico_a_query);

/**
 * @brief Libera la memoria dinámica de una estructura Query y su path asociado.
 * @param query Query a liberar.
 */
void liberar_query(Query* query);

/**
 * @brief Libera la memoria dinámica de una estructura Worker.
 * @param worker Worker a liberar.
 */
void liberar_worker(Worker* worker);

/**
 * @brief Marca un Worker como desocupado y aumenta el semáforo de workers disponibles.
 * @param worker Worker a desocupar.
 */
void desocupar_worker(Worker* worker);

/**
 * @brief Envía un paquete de finalización al Query Control indicando desconexión.
 * @param socket_query Socket al cual enviar el aviso.
 */
void avisar_desconexion_query(int socket_query);

/**
 * @brief Selecciona la Query con mayor prioridad (menor valor numérico) de la lista READY.
 * @return Query* Puntero a la query seleccionada.
 */
Query* seleccionar_query_prioridades();

/**
 * @brief Función comparadora para ordenar/seleccionar Queries por prioridad.
 * @return Puntero a la Query con menor valor de prioridad.
 */
void* comparador_prioridades(void* a, void* b);

/**
 * @brief Busca qué Worker está ejecutando una Query específica.
 * @param query Puntero a la Query.
 * @return Worker* Puntero al Worker que la tiene asignada o NULL.
 */
Worker* buscar_worker_por_query(Query* query);

/**
 * @brief Hilo de Aging (envejecimiento).
 * Recorre periodicamente la lista READY aumentando la prioridad de las Queries que esperaron demasiado.
 * @return NULL
 */
void* aging_monitor(void*);

/**
 * @brief Busca un Worker candidato para ser desalojado.
 * El candidato será aquel ejecutando la Query con peor prioridad (número más alto) 
 * que sea estrictamente mayor al de la nueva query.
 * * @param prioridad_query_nueva Prioridad de la query que intenta ingresar.
 * @return Worker* Worker víctima o NULL si no hay candidatos viables.
 */
Worker* buscar_victima_desalojo(uint32_t prioridad_query_nueva);

#endif