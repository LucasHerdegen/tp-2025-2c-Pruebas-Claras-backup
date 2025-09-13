#include "memory.h"

byte* memory; 
uint32_t cant_paginas;
uint32_t paginas_libres;
t_list* file_tags;
bool* bitmap;
uint32_t fid_global = 0;

void iniciar_memoria_interna()
{
    memory = malloc(config_worker.tam_memoria);
    memset(memory, 0, config_worker.tam_memoria);
    cant_paginas = config_worker.tam_memoria / tam_pagina;
    paginas_libres = cant_paginas;
    file_tags = list_create();
    bitmap = malloc(config_worker.tam_memoria);
    memset(bitmap, 0, paginas_libres);
}

byte* get_frame(int frame)
{
    byte* frame_ptr = memory + frame * tam_pagina;
    return frame_ptr;
}

byte* get_address(int frame_num)
{
    byte *memory_ptr = memory + tam_pagina * frame_num;
    return memory_ptr;
}

FileTag* get_filetag(const char* file, const char* tag)
{
    FileTag* file_tag = NULL;

    for (int i = 0; i < list_size(file_tags); ++i)
    {
        file_tag = (FileTag*)list_get(file_tags, i);

        if (strcmp(file_tag->file, file) == 0 && strcmp(file_tag->tag, tag) == 0 )
            return file_tag;
    }

    return NULL;
}

void* search_free_frame()
{
    for (uint32_t i = 0; i < paginas_libres; ++i)
    {     
        if (bitmap[i] == 0)
        {
            bitmap[i] = 1; 
            return (void*) i; 
        }
    }
    return (void*)FREE_FRAME_NOT_FOUND; 
}

int crear_filetag(char* file, char* tag, double size)
{
    const int total_paginas = (int)ceil(size / tam_pagina); 

    if (total_paginas > paginas_libres)
        return NOT_ENOUGH_MEMORY; 

    paginas_libres -= total_paginas;

    FileTag* file_tag = malloc(sizeof(FileTag));
    memset(file_tag, 0, sizeof(FileTag));
    
    file_tag->file = file;
    file_tag->tag = tag;
    file_tag->size = size; 
    file_tag->paginas = malloc(sizeof(Page) * size);

    list_add(file_tags, file_tag); 

    return 0;
}

int write_mem(const char* file, const char* tag, uint32_t dir_base, void* buffer, size_t buffer_size)
{
    FileTag* file_tag = get_filetag(file, tag);

    if (!file_tag)
        return FILE_NOT_FOUND;
}
