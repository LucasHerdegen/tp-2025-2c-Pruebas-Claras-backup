#ifndef MEMORY_H
#define MEMORY_H

#include "globales.h"

#define PAGE_FAULT 0
#define PAGE_EMPTY 1
#define SUCCESS 0
#define OWNER_FOUND 0
#define OWNER_NOT_FOUND -1
#define FREE_FRAME_NOT_FOUND -1
#define FILE_NOT_FOUND -1
#define NOT_ENOUGH_MEMORY -2
#define MEMORY_INCONSISTENCY -3


typedef uint8_t byte; 

typedef struct 
{
    bool uso; 
    bool modificado; 
    bool presencia; 
    int frame_number;
    uint64_t last_used;
    bool en_storage;
} Page;

typedef struct 
{
    char* file;
    char* tag;
    uint32_t size_bytes;
    uint32_t page_count;
    Page* paginas; 
} FileTag;

extern t_list* file_tags;

/* Inicialización / destrucción */

/**
 * @brief Inicializa las estructuras de la Memoria Interna.
 *
 * Reserva el espacio contiguo de memoria (malloc), inicializa el bitmap de frames
 * y las listas administrativas.
 */
void iniciar_memoria_interna();

/**
 * @brief Libera toda la memoria y estructuras administrativas.
 */
void destruir_memoria_interna();

/* Acceso físico */

/**
 * @brief Obtiene el puntero real al inicio de un frame en la memoria asignada.
 *
 * @param frame_num Número de marco físico.
 * @return byte* Puntero al inicio del marco o NULL si es inválido.
 */
byte* get_frame_ptr(int frame_num);

/**
 * @brief Busca un marco libre en el bitmap.
 *
 * @return int Número de marco libre o FREE_FRAME_NOT_FOUND si no hay.
 */
int search_free_frame();

/**
 * @brief Selecciona una víctima para reemplazo usando LRU (Least Recently Used).
 *
 * @param ft_owner FileTag que solicita la página (para logs).
 * @param page_idx Índice de página solicitada.
 * @param qid ID de la Query.
 * @return int Número de marco liberado listo para usar.
 */
int lru_select_victim_frame(FileTag* ft_owner, uint32_t page_idx, uint32_t qid);

/**
 * @brief Selecciona una víctima para reemplazo usando Clock Modificado.
 *
 * @param ft_owner FileTag que solicita la página.
 * @param page_idx Índice de página solicitada.
 * @param qid ID de la Query.
 * @return int Número de marco liberado listo para usar.
 */
int clock_m_select_victim_frame(FileTag* ft_owner, uint32_t page_idx, uint32_t qid);

/* FileTag */

/**
 * @brief Busca la estructura administrativa de un archivo cargado en memoria.
 *
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @return FileTag* Puntero a la estructura o NULL si no existe.
 */
FileTag* get_filetag(const char* file, const char* tag);

/**
 * @brief Crea una nueva entrada administrativa para un File:Tag.
 *
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @return int SUCCESS o código de error.
 */
int crear_filetag(const char* file, const char* tag);

/**
 * @brief Identifica a qué File:Tag pertenece un marco físico específico.
 *
 * @param frame Número de marco físico.
 * @param out_owner Puntero de salida para el FileTag propietario.
 * @param out_page_index Puntero de salida para el índice de página lógica.
 * @return int OWNER_FOUND o OWNER_NOT_FOUND.
 */
int find_owner_of_frame(uint64_t frame, FileTag** out_owner, uint32_t* out_page_index);

/* Operaciones básicas */

/**
 * @brief Escribe datos en la memoria simulada para un File:Tag.
 *
 * Gestiona la escritura a través de múltiples páginas y page faults si es necesario.
 *
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @param dir_base Dirección lógica base de escritura.
 * @param buffer Datos a escribir.
 * @param buffer_size Cantidad de bytes a escribir.
 * @param qid ID de la Query.
 * @return int SUCCESS o código de error.
 */
int write_file(const char* file, const char* tag, uint32_t dir_base, const void* buffer, uint32_t buffer_size, uint32_t qid);

/**
 * @brief Lee datos de la memoria simulada de un File:Tag.
 *
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @param dir_base Dirección lógica base de lectura.
 * @param out_buffer Buffer donde se copiarán los datos leídos.
 * @param buffer_size Cantidad de bytes a leer.
 * @param qid ID de la Query.
 * @return int SUCCESS o código de error.
 */
int read_file(const char* file, const char* tag, uint32_t dir_base, char* out_buffer, uint32_t buffer_size,uint32_t qid);

/* Helpers para integracion con Storage */

/**
 * @brief Solicita una página al Storage y la carga en un marco físico.
 *
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @param page_number Número de página lógica.
 * @param dest_frame Puntero al marco físico destino.
 * @param frame_num Número de marco físico (para logs).
 * @param qid ID de la Query.
 * @return int SUCCESS o código de error.
 */
int fetch_page_from_storage(const char* file, const char* tag, uint32_t page_number, byte* dest_frame, int frame_num, uint32_t qid);

/**
 * @brief Envía el contenido de una página modificada al Storage para persistencia.
 *
 * @param owner Estructura FileTag propietaria.
 * @param page_number Número de página lógica a flushear.
 * @return int SUCCESS o código de error.
 */
int flush_page_to_storage(FileTag* owner, uint32_t page_number, uint32_t qid);

/**
 * @brief Redimensiona la tabla de páginas de un File:Tag.
 *
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @param size_bytes Nuevo tamaño en bytes.
 * @param qid ID de la Query.
 * @return int SUCCESS o código de error.
 */
int truncate_file(const char* file, const char* tag, uint32_t size_bytes, uint32_t qid);

/**
 * @brief Maneja la ausencia de página (Page Fault).
 *
 * Ejecuta el algoritmo de reemplazo para obtener un marco y carga la página.
 *
 * @param ft Estructura FileTag.
 * @param pg Puntero a la entrada de la página.
 * @param page_idx Índice de página.
 * @param qid ID de la Query.
 */
void page_fault(FileTag* ft, Page* pg, uint32_t page_idx, uint32_t qid); 

/**
 * @brief Escribe en un marco físico específico aplicando retardos.
 *
 * @param page Puntero a la estructura Page (para actualizar bits).
 * @param buffer Datos a escribir.
 * @param size Cantidad de bytes.
 * @param offset_in_page Desplazamiento dentro del marco.
 * @return int SUCCESS.
 */
int write_page(Page* page, const byte* buffer, const uint32_t size, const uint32_t offset_in_page); 

/**
 * @brief Lee de un marco físico específico aplicando retardos.
 *
 * @param page Puntero a la estructura Page (para actualizar bits).
 * @param dst Buffer destino.
 * @param size Cantidad de bytes.
 * @param offset_in_page Desplazamiento dentro del marco.
 * @return int SUCCESS.
 */
int read_page(Page* page, byte* dst, const uint32_t size, const uint32_t offset_in_page);

/**
 * @brief Realiza un flush (persistencia) de todas las páginas modificadas de un File:Tag.
 *
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @return int SUCCESS o código de error.
 */
int flush_file(const char* file, const char* tag, uint32_t qid);

/**
 * @brief Recorre todos los archivos en memoria y flushea aquellos con modificaciones.
 * * Utilizado principalmente ante un desalojo.
 */
void flush_all_modified_files(uint32_t);

/**
 * @brief Elimina un File:Tag de la memoria, liberando sus marcos asociados.
 *
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @param qid ID de la Query.
 * @return int SUCCESS.
 */
int delete_filetag(char* file, char* tag, uint32_t qid);

/**
 * @brief Elimina la estructura administrativa de la lista global.
 *
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 */
void remove_filetag(char* file, char* tag);

/**
 * @brief Intenta recuperar un File:Tag en caso de que no se encuentre en memoria interna.
 * * Lo crea en memoria interna si lo encuentra, si no retorna error. 
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @param qid Query ID para logs.
 */
int recuperar_filetag_de_storage(char* file, char* tag, uint32_t qid);

/**
 * @brief Busca un File:Tag independientemente si se encuentra en memoria interna o en Storage.
 * @param file Nombre del archivo.
 * @param tag Tag del archivo.
 * @param qid Query ID para logs.
 * @return FileTag* el File:Tag buscado. NULL en caso de no encontrarlo en ningún lado.
 */
FileTag* get_or_recover_filetag(const char* file, const char* tag, uint32_t qid);

/**
 * @brief Crea un nuevo FileTag a partir de uno ya existente. El nuevo FileTag apuntará a las mismas que el original.
 * @param file Archivo original.
 * @param tag Tag original.
 * @param file_destino Archivo destino creado.
 * @param tag_destino Tag destino creado.
 * @param qid Query ID para logs.
 * @return int Status.
 */
int tag_file(const char* file, const char* tag, const char* file_destino, const char* tag_destino, uint32_t qid);

#endif