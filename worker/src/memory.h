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
void iniciar_memoria_interna();

void destruir_memoria_interna();

/* Acceso físico */
byte* get_frame_ptr(int frame_num);

int search_free_frame();

int lru_select_victim_frame(FileTag* ft_owner, uint32_t page_idx, uint32_t qid);

int clock_m_select_victim_frame(FileTag* ft_owner, uint32_t page_idx, uint32_t qid);

/* FileTag */
FileTag* get_filetag(const char* file, const char* tag);

int crear_filetag(const char* file, const char* tag);

int find_owner_of_frame(uint64_t frame, FileTag** out_owner, uint32_t* out_page_index);

/* Operaciones básicas */
int write_file(const char* file, const char* tag, uint32_t dir_base, const void* buffer, uint32_t buffer_size, uint32_t qid);

int read_file(const char* file, const char* tag, uint32_t dir_base, char* out_buffer, uint32_t buffer_size,uint32_t qid);

/* Helpers para integracion con Storage */
int fetch_page_from_storage(const char* file, const char* tag, uint32_t page_number, byte* dest_frame, int frame_num, uint32_t qid);

int flush_page_to_storage(FileTag* owner, uint32_t page_number);

int truncate_file(const char* file, const char* tag, uint32_t size_bytes, uint32_t qid);

void page_fault(FileTag* ft, Page* pg, uint32_t page_idx, uint32_t qid); 

int write_page(Page* page, const byte* buffer, const uint32_t size, const uint32_t offset_in_page); 

int read_page(Page* page, byte* dst, const uint32_t size, const uint32_t offset_in_page);

int flush_file(const char* file, const char* tag);

void flush_all_modified_files();

int delete_filetag(char* file, char* tag, uint32_t qid);

void remove_filetag(char* file, char* tag);

#endif