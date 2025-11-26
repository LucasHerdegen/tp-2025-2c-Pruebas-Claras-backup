#include "memory.h"

byte* memory = NULL; 
uint32_t cant_paginas = 0;
uint32_t paginas_libres = 0;
t_list* file_tags = NULL;
bool* bitmap = NULL;
static uint64_t access_counter = 0;
static uint64_t frame_pointer = 0;

int (*algoritmo_remplazo)(FileTag*, uint32_t, uint32_t);

void iniciar_memoria_interna(void)
{
    if (tam_pagina <= 0)
    {
        log_error(logger, "tam_pagina <= 0 al iniciar memoria");
        exit(EXIT_FAILURE);
    }

    memory = malloc(config_worker.tam_memoria);

    if (!memory)
    {
        log_error(logger, "No se pudo reservar memoria interna");
        exit(EXIT_FAILURE);
    }

    memset(memory, 0, config_worker.tam_memoria);

    cant_paginas = config_worker.tam_memoria / tam_pagina;
    paginas_libres = cant_paginas;

    file_tags = list_create();

    bitmap = calloc(cant_paginas, sizeof(bool));

    if (!bitmap)
    {
        log_error(logger, "No se pudo reservar bitmap... Terminando.");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "## Memoria interna inicializada: %u bytes, %u páginas de %u bytes",
             config_worker.tam_memoria, cant_paginas, tam_pagina);

    if (strcmp(config_worker.algoritmo_reemplazo, "LRU") == 0)
        algoritmo_remplazo = lru_select_victim_frame;
    else if (strcmp(config_worker.algoritmo_reemplazo, "CLOCK-M") == 0)
        algoritmo_remplazo = clock_m_select_victim_frame;
    else
    {
        log_error(logger, "Algoritmo de reemplazo no reconocido.");
        exit(EXIT_FAILURE);
    }
    
}

void destruir_memoria_interna()
{
    if (file_tags)
    {
        while (list_size(file_tags) > 0)
        {
            FileTag* ft = list_remove(file_tags, 0);
            if (ft)
            {
                if (ft->file) free(ft->file);
                if (ft->tag) free(ft->tag);
                if (ft->paginas) free(ft->paginas);
                free(ft);
            }
        }

        list_destroy(file_tags);
        file_tags = NULL;
    }

    if (bitmap) { free(bitmap); bitmap = NULL; }
    if (memory) { free(memory); memory = NULL; }

    log_info(logger, "Memoria interna liberada.");
}

byte* get_frame_ptr(int frame_num)
{
    if (frame_num < 0 || (uint32_t)frame_num >= cant_paginas) 
        return NULL;

    return memory + ((size_t)frame_num * tam_pagina);
}

int search_free_frame(void)
{
    for (uint32_t i = 0; i < cant_paginas; ++i)
    {
        if (!bitmap[i])
        {
            bitmap[i] = true;
            paginas_libres = (paginas_libres > 0) ? paginas_libres - 1 : 0;
            return (int)i;
        }
    }

    return FREE_FRAME_NOT_FOUND;
}

int find_owner_of_frame(uint64_t frame, FileTag** out_owner, uint32_t* out_page_index)
{
    for (int i = 0; i < list_size(file_tags); ++i)
    {
        FileTag* ft = (FileTag*)list_get(file_tags, i);
        for (uint32_t p = 0; p < ft->page_count; ++p)
        {
            if (ft->paginas[p].presencia && ft->paginas[p].frame_number == frame)
            {
                if (out_owner) *out_owner = ft;
                if (out_page_index) *out_page_index = p;
                return OWNER_FOUND;
            }
        }
    }

    return OWNER_NOT_FOUND;
}

int lru_select_victim_frame(FileTag* ft_owner, uint32_t page_idx, uint32_t qid)
{
    int free_frame = search_free_frame();
    if (free_frame != FREE_FRAME_NOT_FOUND) return free_frame;

    uint64_t min_last = UINT64_MAX;
    FileTag* victim_owner = NULL;
    uint32_t victim_page = 0;
    bool found = false;

    for (size_t i = 0; i < list_size(file_tags); ++i)
    {
        FileTag* ft = (FileTag*)list_get(file_tags, i);
        for (uint32_t p = 0; p < ft->page_count; ++p)
        {
            Page* pg = &ft->paginas[p];
            if (pg->presencia)
            {
                if (pg->last_used < min_last)
                {
                    min_last = pg->last_used;
                    victim_owner = ft;
                    victim_page = p;
                    found = true;
                }
            }
        }
    }

    if (!found) 
        return FREE_FRAME_NOT_FOUND; // no hay páginas cargadas ??!
    
    int frame = victim_owner->paginas[victim_page].frame_number;

    if (victim_owner->paginas[victim_page].modificado)
    {
        int flush_res = flush_page_to_storage(victim_owner, victim_page, qid);

        if (flush_res != 0)
        {
            log_error(logger, "flush_page_to_storage falló para %s:%s pag %u", victim_owner->file, victim_owner->tag, victim_page);
            return FREE_FRAME_NOT_FOUND;
        }
        
        victim_owner->paginas[victim_page].modificado = false;
        victim_owner->paginas[victim_page].en_storage = true;
    }

    log_info(logger, "## Query %u: Se reemplaza la página %s:%s/%u por la %s:%s/%u",
        qid, victim_owner->file, victim_owner->tag, victim_page, ft_owner->file, ft_owner->tag, page_idx);
    
    // liberar la página del owner
    victim_owner->paginas[victim_page].presencia = false;
    victim_owner->paginas[victim_page].frame_number = -1;
    victim_owner->paginas[victim_page].uso = false;
    victim_owner->paginas[victim_page].last_used = 0;

    if (frame >= 0 && (uint32_t)frame < cant_paginas)
        return frame;

    return FREE_FRAME_NOT_FOUND;
}

int clock_m_select_victim_frame(FileTag* ft_owner, uint32_t page_idx, uint32_t qid)
{
    int free_frame = search_free_frame();
    if (free_frame != FREE_FRAME_NOT_FOUND) return free_frame;

    for (int paso = 0; paso < 4; paso++) 
    {
        for (uint32_t count = 0; count < cant_paginas; count++) 
        {
            FileTag* ft_exam = NULL;
            uint32_t page_exam = 0;
            
            int owner_status = find_owner_of_frame(frame_pointer, &ft_exam, &page_exam);

            if (owner_status == OWNER_FOUND) 
            {
                Page* pg = &ft_exam->paginas[page_exam];
                bool es_victima = false;

                if (paso % 2 == 0) 
                {
                    if (!pg->uso && !pg->modificado) 
                        es_victima = true;   
                } 
                else
                {
                    if (!pg->uso && pg->modificado) 
                        es_victima = true;
                    
                    if (pg->uso) 
                        pg->uso = false;          
                }

                if (es_victima) 
                {
                    int frame_victima = frame_pointer;
                    frame_pointer = (frame_pointer + 1) % cant_paginas;

                    if (pg->modificado)
                    {
                        int flush_res = flush_page_to_storage(ft_exam, page_exam, qid);
                        if (flush_res != SUCCESS)
                        {
                            log_error(logger, "Fallo flush al desalojar por Clock-M");
                            return FREE_FRAME_NOT_FOUND;
                        }
                            
                    
                        pg->modificado = false;
                        pg->en_storage = true;
                    }

                    log_info(logger, "## Query %u: Se reemplaza la página %s:%s/%u por la %s:%s/%u",
                        qid, ft_exam->file, ft_exam->tag, page_exam, ft_owner->file, ft_owner->tag, page_idx);

                    pg->presencia = false;
                    pg->frame_number = -1;
                    pg->uso = false;
                    pg->last_used = 0;

                    return frame_victima;
                }
            }

            frame_pointer = (frame_pointer + 1) % cant_paginas;
        }
    }

    log_error(logger, "Error crítico: Clock-M no encontró víctima tras 4 vueltas.");
    return FREE_FRAME_NOT_FOUND;
}

FileTag* get_filetag(const char* file, const char* tag)
{
    if (!file || !tag) return NULL;

    for (size_t i = 0; i < list_size(file_tags); ++i)
    {
        FileTag* ft = (FileTag*)list_get(file_tags, i);
        if (ft->file && ft->tag && strcmp(ft->file, file) == 0 && strcmp(ft->tag, tag) == 0)
            return ft;
    }
    
    return NULL;
}

int crear_filetag(const char* file, const char* tag)
{
    if (!file || !tag) return MEMORY_INCONSISTENCY;

    FileTag* ft = malloc(sizeof(FileTag));
    if (!ft) return MEMORY_INCONSISTENCY;
    memset(ft, 0, sizeof(FileTag));

    ft->file = strdup(file);
    ft->tag = strdup(tag);
    ft->size_bytes = 0;
    ft->page_count = 0;
    ft->paginas = NULL;

    list_add(file_tags, ft);

    return SUCCESS;
}

void page_fault(FileTag* ft, Page* pg, uint32_t page_idx, uint32_t qid)
{
    int frame = algoritmo_remplazo(ft, page_idx, qid); 
    
    if (frame == FREE_FRAME_NOT_FOUND)
    {
        log_error(logger, "No hay frames disponibles ni se pudo reemplazar");
        return;
    }

    byte* dst = get_frame_ptr(frame);

    if (!pg->en_storage)
        memset(dst, 0, tam_pagina);
    else
    {
        int fetch_res = fetch_page_from_storage(ft->file, ft->tag, page_idx, dst, frame, qid);

        if (fetch_res != SUCCESS)
        {
            log_error(logger, "Error a la hora de conseguir la página...");
            exit(EXIT_FAILURE);
        }
    }

    pg->frame_number = frame;
    pg->presencia = true;
    pg->modificado = false;
    pg->uso = true;
    pg->last_used = ++access_counter;

    log_info(logger,
        "## Query %u: Se asigna el Marco: %d a la Página: %u perteneciente al - File: %s - Tag: %s",
        qid, frame, page_idx, ft->file, ft->tag);
}

int write_page(Page* page, const byte* buffer, const uint32_t size, const uint32_t offset_in_page)
{
    usleep(config_worker.retardo_memoria * 1000);

    byte* frame_ptr = get_frame_ptr(page->frame_number);

    if (!frame_ptr)
        return MEMORY_INCONSISTENCY;

    memcpy(frame_ptr + offset_in_page, buffer, size);
    page->modificado = true;
    page->uso = true;
    page->last_used = ++access_counter;

    return SUCCESS;
}

int read_page(Page* page, byte* dst, const uint32_t size, const uint32_t offset_in_page)
{
    usleep(config_worker.retardo_memoria * 1000);

    byte* frame_ptr = get_frame_ptr(page->frame_number);
    
    if (!frame_ptr)
        return MEMORY_INCONSISTENCY;
    
    memcpy(dst, frame_ptr + offset_in_page, size);
    
    page->uso = true;
    page->last_used = ++access_counter;
    
    return 0;
}


int write_file(const char* file, const char* tag, uint32_t dir_base, const void* buffer, uint32_t buffer_size, uint32_t qid)
{
    if (!file || !tag || !buffer) return MEMORY_INCONSISTENCY;

    FileTag* ft = get_or_recover_filetag(file, tag, qid);
    if (!ft) return FILE_NOT_FOUND;

    uint64_t end = (uint64_t)dir_base + buffer_size;
    if (end > ft->size_bytes)
    {
        log_warning(logger, "write_file fuera de limite: dir_base %u + size %u > file size %u",
                    dir_base, buffer_size, ft->size_bytes);
        return MEMORY_INCONSISTENCY;
    }

    const byte* src = (const byte*)buffer;
    uint32_t remaining = buffer_size;
    uint32_t logical_offset = dir_base;

    while (remaining > 0) 
    {
        uint32_t page_idx = logical_offset / tam_pagina;
        uint32_t offset_in_page = logical_offset % tam_pagina;
        uint32_t can_write = (uint32_t)tam_pagina - offset_in_page;
        if (can_write > remaining) can_write = remaining;

        Page* pg = &ft->paginas[page_idx];

        // Si no está en memoria, cargar/asignar frame
        if (!pg->presencia)
            page_fault(ft, pg, page_idx, qid);
        
        if (write_page(pg, src, can_write, offset_in_page) != SUCCESS)
        {
            log_error(logger, "Fallo al escribir en página (posible error de Swap/Storage)");
            return MEMORY_INCONSISTENCY; 
        }

        src += can_write;
        remaining -= can_write;
        logical_offset += can_write;
    }

    log_info(logger, "Write a %s:%s bytes=%u base=%u", ft->file, ft->tag, buffer_size, dir_base);
    return SUCCESS;
}

int read_file(const char* file, const char* tag, uint32_t dir_base, char* out_buffer, uint32_t buffer_size, uint32_t qid)
{
    if (!file || !tag || !out_buffer) return MEMORY_INCONSISTENCY;

    FileTag* ft = get_or_recover_filetag(file, tag, qid);
    if (!ft) return FILE_NOT_FOUND;

    uint64_t end = (uint64_t)dir_base + buffer_size;
    if (end > ft->size_bytes)
    {
        log_warning(logger, "read_file fuera de limite: dir_base %u + size %u > file size %u",
                    dir_base, buffer_size, ft->size_bytes);
        return MEMORY_INCONSISTENCY;
    }

    byte* dst = (byte*)out_buffer;
    uint32_t remaining = buffer_size;
    uint32_t logical_offset = dir_base;

    while (remaining > 0)
    {
        uint32_t page_idx = logical_offset / tam_pagina;
        uint32_t offset_in_page = logical_offset % tam_pagina;
        uint32_t can_read = (uint32_t)tam_pagina - offset_in_page;
        if (can_read > remaining) can_read = remaining;

        Page* pg = &ft->paginas[page_idx];
        if (!pg->presencia)
            page_fault(ft, pg, page_idx, qid);
        

        if (read_page(pg, dst, can_read, offset_in_page) != SUCCESS)
        {
            log_error(logger, "Fallo al leer de página (posible error de Swap/Storage)");
            return MEMORY_INCONSISTENCY;
        }

        dst += can_read;
        remaining -= can_read;
        logical_offset += can_read;
    }

    log_info(logger, "Read %u bytes from %s:%s base=%u", buffer_size, ft->file, ft->tag, dir_base);
    return SUCCESS;
}

// fetch: trae una página (page_number) desde Storage y la copia en dest_frame (tam_pagina bytes).
int fetch_page_from_storage(const char* file, const char* tag, uint32_t page_number, byte* dest_frame, int frame_num, uint32_t qid)
{
    if (!file || !tag || !dest_frame) return MEMORY_INCONSISTENCY;

    log_info(logger, "## Memoria Miss - File: %s Tag: %s Pagina: %u", file, tag, page_number);

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = FETCH_PAGE;
    agregar_a_paquete(paquete, &qid, sizeof(uint32_t));
    agregar_a_paquete(paquete, (char*)file, strlen(file) + 1);
    agregar_a_paquete(paquete, (char*)tag, strlen(tag) + 1);
    agregar_a_paquete(paquete, &page_number, sizeof(uint32_t));

    int res = enviar_paquete(paquete, socket_storage);
    eliminar_paquete(paquete);

    if (res < 0)
    {
        log_error(logger, "fetch_page: Storage desconectado al enviar READ");
        exit(EXIT_FAILURE);
    }

    int cod = recibir_operacion(socket_storage);

    if (cod == -1)
    {
        log_error(logger, "fetch_page: Storage se desconectó");
        exit(EXIT_FAILURE);
    }

    if (cod == PAGE_NOT_FOUND)
    {
        log_error(logger, "fetch_page: Storage no encontró la página: %u", page_number);
        return MEMORY_INCONSISTENCY;
    }

    if (cod != FETCH_PAGE_RESPONSE)
    {
        log_warning(logger, "fetch_page: codigo inesperado de parte de Storage: %d", cod);
        return MEMORY_INCONSISTENCY;
    }

    t_list* respuesta = recibir_paquete(socket_storage);
    if (list_size(respuesta) < 1)
    {
        list_destroy_and_destroy_elements(respuesta, free);
        log_error(logger, "fetch_page: paquete de Storage sin datos");
        return MEMORY_INCONSISTENCY;
    }

    void* data = list_get(respuesta, 1);
    memcpy(dest_frame, data, tam_pagina);
    list_destroy_and_destroy_elements(respuesta, free);

    log_info(logger, "## Query %u: - Memoria Add - File: %s - Tag: %s - Pagina: %u - Marco: %d",
        qid, file, tag, page_number, frame_num);
    
    return SUCCESS;
}

// flush: escribe la página page_number del owner en Storage
int flush_page_to_storage(FileTag* owner, uint32_t page_number, uint32_t qid)
{
    if (!owner) return OWNER_NOT_FOUND;
    if (page_number >= owner->page_count) return MEMORY_INCONSISTENCY;
    int frame = owner->paginas[page_number].frame_number;
    if (frame < 0) return MEMORY_INCONSISTENCY;

    byte* src = get_frame_ptr(frame);
    if (!src) return MEMORY_INCONSISTENCY;

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = SWAP_PAGE;
    agregar_a_paquete(paquete, &qid, sizeof(uint32_t));
    agregar_a_paquete(paquete, owner->file, strlen(owner->file) + 1);
    agregar_a_paquete(paquete, owner->tag, strlen(owner->tag) + 1);
    agregar_a_paquete(paquete, &page_number, sizeof(uint32_t));
    agregar_a_paquete(paquete, src, tam_pagina);
    
    int res = enviar_paquete(paquete, socket_storage);
    eliminar_paquete(paquete);

    if (res < 0)
    {
        log_error(logger, "flush_page: Storage desconectado al enviar WRITE");
        exit(EXIT_FAILURE);
    }

    int cod = recibir_operacion(socket_storage);

    if (cod != SWAP_PAGE_RESPONSE)
    {
        log_error(logger, "Error: código de operación [%d] inesperado de Storage", cod);
        exit(EXIT_FAILURE);
    }

    t_list* storage_response = recibir_paquete(socket_storage);
    bool operation_result = *(bool*)list_get(storage_response, 0);

    list_destroy_and_destroy_elements(storage_response, free);

    if (!operation_result)
    {
        log_error(logger, "Error: Storage no pudo escribir la página %u de %s:%s.",
            page_number, owner->file, owner->tag);
        return MEMORY_INCONSISTENCY;
    }

    owner->paginas[page_number].en_storage = true;

    log_info(logger, "Bloque fisico reservado/escrito (flush) - File: %s Tag: %s Pag: %u",
        owner->file, owner->tag, page_number);

    return SUCCESS;
}


int truncate_file(const char* file, const char* tag, uint32_t size_bytes, uint32_t qid)
{
    if (!file || !tag) return MEMORY_INCONSISTENCY;

    FileTag* ft = get_or_recover_filetag(file, tag, qid);
    if (!ft) return OWNER_NOT_FOUND;

    uint32_t new_pages = (size_bytes == 0) ? 0 : (size_bytes + tam_pagina - 1) / tam_pagina;

    /* Crecimiento */
    if (new_pages > ft->page_count)
    {
        ft->paginas = realloc(ft->paginas, new_pages * sizeof(Page));
        if (!ft->paginas) return MEMORY_INCONSISTENCY;

        for (uint32_t p = ft->page_count; p < new_pages; ++p)
        {
            ft->paginas[p].presencia = false;
            ft->paginas[p].modificado = false;
            ft->paginas[p].uso = false;
            ft->paginas[p].frame_number = -1;
            ft->paginas[p].last_used = 0;
            ft->paginas[p].en_storage = false;
        }

        log_info(logger, "truncate_file: %s:%s crece de %u -> %u páginas",
            file, tag, ft->page_count, new_pages);
    }
    /* Reducción */
    else if (new_pages < ft->page_count)
    {
        for (uint32_t p = new_pages; p < ft->page_count; ++p)
        {
            Page* pg = &ft->paginas[p];
            if (pg->presencia && pg->frame_number >= 0)
            {
                if (pg->modificado)
                    log_info(logger, "Truncate: Descartando pagina modificada %u de %s:%s",
                    p, ft->file, ft->tag);

                bitmap[pg->frame_number] = false;
                paginas_libres++;

                log_info(logger, "## Query %u: Se libera el Marco: %d perteneciente al - File: %s - Tag: %s",
                    qid, pg->frame_number, ft->file, ft->tag);
            }
        }

        ft->paginas = realloc(ft->paginas, new_pages * sizeof(Page));

        log_info(logger, "truncate_file: %s:%s se reduce de %u -> %u páginas",
            file, tag, ft->page_count, new_pages);
    }

    ft->page_count = new_pages;
    ft->size_bytes = size_bytes;

    return SUCCESS;
}

int flush_file(const char* file, const char* tag, uint32_t qid)
{
    if (!file || !tag) return MEMORY_INCONSISTENCY;

    FileTag* ft = get_or_recover_filetag(file, tag, qid);
    if (!ft) return OWNER_NOT_FOUND;

    uint32_t modified_count = 0;

    log_info(logger, "Iniciando FLUSH iterativo de %s:%s (Query %u)", file, tag, qid);

    for (uint32_t i = 0; i < ft->page_count; i++)
    {
        if (ft->paginas[i].modificado)
        {
            if (!ft->paginas[i].presencia || ft->paginas[i].frame_number == -1)
            {
                log_warning(logger, "Inconsistencia: Pagina %u figura modificada pero no está en memoria. Saltando.", i);
                ft->paginas[i].modificado = false; 
                continue;
            }

            int res = flush_page_to_storage(ft, i, qid);

            if (res != SUCCESS)
            {
                log_error(logger, "Fallo al enviar SWAP_PAGE para la página %u de %s:%s. Abortando FLUSH.", 
                          i, file, tag);
                return MEMORY_INCONSISTENCY;
            }

            ft->paginas[i].modificado = false;

            modified_count++;
        }
    }

    log_info(logger, "FLUSH %s:%s finalizado -> %u páginas sincronizadas con SWAP_PAGE", 
             file, tag, modified_count);

    return SUCCESS;
}

int delete_filetag(char* file, char* tag, uint32_t qid)
{
    if (!file || !tag) return MEMORY_INCONSISTENCY;

    FileTag* ft = get_or_recover_filetag(file, tag, qid);
    if (!ft) return OWNER_NOT_FOUND;

    for (uint32_t i = 0; i < ft->page_count; i++)
    {
        Page* pg = &ft->paginas[i];

        if (pg && pg->frame_number >= 0)
        {
            bitmap[pg->frame_number] = false;
            paginas_libres++;

            log_info(logger, "## Query %u: Se libera el Marco: %d perteneciente al - File: %s - Tag: %s",
                    qid, pg->frame_number, ft->file, ft->tag);
        }
    }

    remove_filetag(file, tag);

    if (ft->paginas) free(ft->paginas);
    if (ft->file) free(ft->file);
    if(ft->tag) free(ft->tag);
    if (ft) free(ft);

    return SUCCESS;
}

void remove_filetag(char* file, char* tag)
{
    if (!file || !tag) return;

    for (size_t i = 0; i < list_size(file_tags); ++i)
    {
        FileTag* ft = (FileTag*)list_get(file_tags, i);
        if (ft->file && ft->tag && strcmp(ft->file, file) == 0 && strcmp(ft->tag, tag) == 0)
        {
            list_remove(file_tags, i);
            return;
        }       
    }
}

void flush_all_modified_files(uint32_t qid)
{
    log_info(logger, "Iniciando flush implícito por desalojo...");

    for (int i = 0; i < list_size(file_tags); i++)
    {
        FileTag* ft = (FileTag*)list_get(file_tags, i);
        bool tiene_modificaciones = false;

        for (uint32_t p = 0; p < ft->page_count; p++)
        {
            if (ft->paginas[p].modificado)
            {
                tiene_modificaciones = true;
                break; // Basta con una página modificada para flushear todo el File:Tag
            }
        }

        if (tiene_modificaciones)
        {
            log_info(logger, "Desalojo: Se encontraron modificaciones en %s:%s. Flusheando...", ft->file, ft->tag);
            flush_file(ft->file, ft->tag, qid);
        }
    }
    
    log_info(logger, "Flush implícito por desalojo finalizado.");
}

int recuperar_filetag_de_storage(char* file, char* tag, uint32_t qid)
{
    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = FILESYSTEM_CHECK;
    agregar_a_paquete(paquete, &qid, sizeof(uint32_t));
    agregar_a_paquete(paquete, file, strlen(file) + 1);
    agregar_a_paquete(paquete, tag, strlen(tag) + 1);
    
    enviar_paquete(paquete, socket_storage);
    eliminar_paquete(paquete);

    int cod_op = recibir_operacion(socket_storage);
    if (cod_op != FILESYSTEM_CHECK_RESPONSE)
    {
        log_error(logger, "Error de protocolo al recuperar FileTag");
        return MEMORY_INCONSISTENCY;
    }

    t_list* data = recibir_paquete(socket_storage);
    bool existe = *(bool*)list_get(data, 0);
    uint32_t size = *(uint32_t*)list_get(data, 1);
    list_destroy_and_destroy_elements(data, free);

    if (!existe) return FILE_NOT_FOUND;

    log_info(logger, "## Recuperando contexto de %s:%s (Size: %u) desde Storage", file, tag, size);

    crear_filetag(file, tag);
    FileTag* ft = get_filetag(file, tag);
    uint32_t cant_paginas = (size == 0) ? 0 : (size + tam_pagina - 1) / tam_pagina;
    ft->size_bytes = size;
    ft->page_count = cant_paginas;
    ft->paginas = malloc(sizeof(Page) * cant_paginas);

    for (int i = 0; i < cant_paginas; i++)
    {
        ft->paginas[i].presencia = false;
        ft->paginas[i].frame_number = -1;
        ft->paginas[i].modificado = false;
        ft->paginas[i].uso = false;
        ft->paginas[i].en_storage = true; 
    }

    return SUCCESS;
}

FileTag* get_or_recover_filetag(const char* file, const char* tag, uint32_t qid)
{
    FileTag* ft = get_filetag(file, tag);

    if (ft) return ft;

    int res = recuperar_filetag_de_storage((char*)file, (char*)tag, qid);
    if (res == SUCCESS) return get_filetag(file, tag);
    
    return NULL;
}

int tag_file(const char* file, const char* tag, const char* file_destino, const char* tag_destino, uint32_t qid)
{
    int res = crear_filetag(file_destino, tag_destino);
    if (res != SUCCESS)
    {
        log_error(logger, "Error: no se pudo encontrar %s:%s.", file, tag);
        return MEMORY_INCONSISTENCY;
    }

    FileTag* ft = get_or_recover_filetag(file, tag, qid);
    FileTag* ft_nuevo = get_or_recover_filetag(file_destino, tag_destino, qid);

    if (!ft || !ft_nuevo) return MEMORY_INCONSISTENCY;

    ft_nuevo->size_bytes = ft->size_bytes;
    ft_nuevo->page_count = ft->page_count;

    if (ft->page_count > 0)
    {
        ft_nuevo->paginas = malloc(sizeof(Page) * ft->page_count);
        
        for (int i = 0; i < ft->page_count; i++)
        {
            ft_nuevo->paginas[i].presencia = false;
            ft_nuevo->paginas[i].frame_number = -1;
            ft_nuevo->paginas[i].modificado = false;
            ft_nuevo->paginas[i].uso = false;
            ft_nuevo->paginas[i].en_storage = true;
        }
    }
    else ft_nuevo->paginas = NULL;

    return SUCCESS;
}
