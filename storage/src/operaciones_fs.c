#include "operaciones_fs.h"

// * AVISO: La concurrencia se maneja con un mutex por file:tag (diccionario) + mutex de bitmap + mutex global de hashes + mutex del propio diccionario.

RespuestaOperacionFS crear_file(char *file_name, char *initial_tag)
{
    RespuestaOperacionFS resultado = OPERACION_OK;
    char *ruta_file = NULL;
    char *ruta_tag = NULL;
    char *ruta_logical_blocks = NULL;
    char *ruta_metadata = NULL;
    char *path_bloque_fisico_cero = NULL;
    char *path_bloque_logico_cero = NULL;
    FILE *metadata_file = NULL;

    pthread_mutex_t *mutex_file = obtener_mutex_de_file_tag(file_name, initial_tag);
    pthread_mutex_lock(mutex_file);

    usleep(config_storage.retardo_operaciones * 1000);

    ruta_file = string_from_format("%s/%s", rutas_storage.ruta_files, file_name);
    ruta_tag = string_from_format("%s/%s", ruta_file, initial_tag);

    struct stat st = {0};
    if (stat(ruta_tag, &st) == 0)
    {
        resultado = FILE_TAG_PREEXISTENTE;
        goto cleanup;
    }

    if (stat(ruta_file, &st) != 0)
    {
        if (mkdir(ruta_file, 0777) != 0)
        {
            log_error(logger, "No se pudo crear directorio File. Error: %s", strerror(errno));
            resultado = ERROR_DESCONOCIDO;
            goto cleanup;
        }
    }

    ruta_logical_blocks = string_from_format("%s/logical_blocks", ruta_tag);
    ruta_metadata = string_from_format("%s/metadata.config", ruta_tag);

    if (mkdir(ruta_tag, 0777) != 0)
    {
        log_error(logger, "No se pudo crear el directorio del Tag '%s:%s'. Error: %s", file_name, initial_tag, strerror(errno));
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    if (mkdir(ruta_logical_blocks, 0777) != 0)
    {
        log_error(logger, "No se pudo crear el directorio logical_blocks. Error: %s", strerror(errno));
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    metadata_file = fopen(ruta_metadata, "w");
    if (metadata_file == NULL)
    {
        log_error(logger, "No se pudo crear el archivo metadata.config. Error: %s", strerror(errno));
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    if (strcmp(file_name, "initial_file") == 0 && strcmp(initial_tag, "BASE") == 0)
    {
        fprintf(metadata_file, "TAMAÑO=%d\n", super_block.block_size);
        fprintf(metadata_file, "ESTADO=COMMITED\n");
        fprintf(metadata_file, "BLOCKS=[0]\n");

        path_bloque_fisico_cero = generar_path_bloque_fisico(0);
        path_bloque_logico_cero = string_from_format("%s/000000.dat", ruta_logical_blocks);

        if (link(path_bloque_fisico_cero, path_bloque_logico_cero) != 0)
        {
            log_error(logger, "Error al crear hard link del bloque 0 para 'initial_file:BASE'. Error: %s", strerror(errno));
        }
    }
    else
    {
        fprintf(metadata_file, "TAMAÑO=0\nESTADO=WORK_IN_PROGRESS\nBLOCKS=[]\n");
    }

cleanup:
    if (metadata_file != NULL)
        fclose(metadata_file);

    free(ruta_file);
    free(ruta_tag);
    free(ruta_logical_blocks);
    free(ruta_metadata);
    free(path_bloque_fisico_cero);
    free(path_bloque_logico_cero);

    pthread_mutex_unlock(mutex_file);

    return resultado;
}

RespuestaOperacionFS truncar_archivo(char *file_name, char *tag, uint32_t new_size, uint32_t query_id)
{
    RespuestaOperacionFS resultado = OPERACION_OK;
    METADATA *metadata = NULL;
    char *path_bloque_fisico_cero = NULL;
    char *path_nuevo_bloque_logico = NULL;
    char *path_bloque_fisico = NULL;
    char *path_bloque_logico = NULL;

    pthread_mutex_t *mutex_file = obtener_mutex_de_file_tag(file_name, tag);
    pthread_mutex_lock(mutex_file);

    usleep(config_storage.retardo_operaciones * 1000);

    metadata = cargar_metadata(file_name, tag);
    if (metadata == NULL)
    {
        resultado = FILE_TAG_INEXISTENTE;
        goto cleanup;
    }

    if (metadata->estado == COMMITED)
    {
        resultado = ESCRITURA_NO_PERMITIDA;
        goto cleanup;
    }

    if (new_size % super_block.block_size != 0)
    {
        resultado = LECTURA_O_ESCRITURA_FUERA_DE_LIMITE;
        goto cleanup;
    }

    if (new_size > super_block.fs_size)
    {
        resultado = ESPACIO_INSUFICIENTE;
        goto cleanup;
    }

    int current_size = metadata->tamanio;
    int current_blocks = current_size / super_block.block_size;
    int target_blocks = new_size / super_block.block_size;

    if (target_blocks > current_blocks)
    {
        path_bloque_fisico_cero = generar_path_bloque_fisico(0);

        for (int i = current_blocks; i < target_blocks; i++)
        {
            usleep(config_storage.retardo_acceso_a_bloque * 1000);

            if (path_nuevo_bloque_logico)
                free(path_nuevo_bloque_logico);

            path_nuevo_bloque_logico = generar_path_bloque_logico(file_name, tag, i);

            if (link(path_bloque_fisico_cero, path_nuevo_bloque_logico) != 0)
            {
                log_error(logger, "Error creando hard link para bloque logico %d. Error: %s", i, strerror(errno));
                resultado = ERROR_DESCONOCIDO;
                goto cleanup;
            }

            log_info(logger, "##%d - %s:%s Se agregó el hard link del bloque lógico %d al bloque físico 0.", query_id, file_name, tag, i);

            list_add(metadata->bloques, (void *)(intptr_t)0);
        }
    }
    else if (target_blocks < current_blocks)
    {
        for (int i = current_blocks - 1; i >= target_blocks; i--)
        {
            usleep(config_storage.retardo_acceso_a_bloque * 1000);

            int id_bloque_fisico = (int)(intptr_t)list_get(metadata->bloques, i);

            if (path_bloque_fisico)
                free(path_bloque_fisico);
            if (path_bloque_logico)
                free(path_bloque_logico);

            path_bloque_fisico = generar_path_bloque_fisico(id_bloque_fisico);
            path_bloque_logico = generar_path_bloque_logico(file_name, tag, i);

            struct stat info_bloque;
            if (stat(path_bloque_fisico, &info_bloque) == 0)
            {
                int link_count = info_bloque.st_nlink;

                if (remove(path_bloque_logico) == 0)
                {
                    if (link_count == 2 && id_bloque_fisico != 0)
                    {
                        pthread_mutex_lock(&mutex_bitmap);
                        liberar_bloque_en_bitmap(query_id, id_bloque_fisico);
                        pthread_mutex_unlock(&mutex_bitmap);
                    }
                }
                else
                {
                    log_error(logger, "Error al eliminar hard link: %s", path_bloque_logico);
                    resultado = ERROR_DESCONOCIDO;
                    goto cleanup;
                }
            }

            log_info(logger, "##%d - %s:%s Se eliminó el hard link del bloque lógico %d al bloque físico %d.", query_id, file_name, tag, i, id_bloque_fisico);

            list_remove(metadata->bloques, i);
        }
    }

    metadata->tamanio = new_size;
    escribir_metadata(file_name, tag, metadata);

cleanup:
    if (metadata)
        destruir_metadata(metadata);
    free(path_bloque_fisico_cero);
    free(path_nuevo_bloque_logico);
    free(path_bloque_fisico);
    free(path_bloque_logico);

    pthread_mutex_unlock(mutex_file);

    return resultado;
}

RespuestaOperacionFS tag_file(char *file_origen, char *tag_origen, char *file_destino, char *tag_destino, uint32_t query_id)
{
    RespuestaOperacionFS resultado = OPERACION_OK;
    struct stat st = {0};

    char *ruta_file_origen = NULL;
    char *ruta_tag_origen = NULL;
    char *ruta_file_destino = NULL;
    char *ruta_tag_destino = NULL;
    char *ruta_logical_blocks_destino = NULL;
    char *ruta_metadata_origen = NULL;
    char *ruta_metadata_destino = NULL;
    METADATA *metadata_origen = NULL;
    METADATA *metadata_destino = NULL;
    char *path_bloque_fisico = NULL;
    char *path_nuevo_bloque_logico = NULL;

    pthread_mutex_t *mutex_origen = obtener_mutex_de_file_tag(file_origen, tag_origen);
    pthread_mutex_t *mutex_destino = obtener_mutex_de_file_tag(file_destino, tag_destino);

    pthread_mutex_lock(mutex_origen);

    if (mutex_origen != mutex_destino)
    {
        pthread_mutex_lock(mutex_destino);
    }

    usleep(config_storage.retardo_operaciones * 1000);

    ruta_file_origen = string_from_format("%s/%s", rutas_storage.ruta_files, file_origen);
    ruta_tag_origen = string_from_format("%s/%s", ruta_file_origen, tag_origen);
    ruta_file_destino = string_from_format("%s/%s", rutas_storage.ruta_files, file_destino);
    ruta_tag_destino = string_from_format("%s/%s", ruta_file_destino, tag_destino);
    ruta_logical_blocks_destino = string_from_format("%s/logical_blocks", ruta_tag_destino);
    ruta_metadata_origen = generar_path_metadata(file_origen, tag_origen);
    ruta_metadata_destino = generar_path_metadata(file_destino, tag_destino);

    if (stat(ruta_tag_origen, &st) != 0 || !S_ISDIR(st.st_mode))
    {
        resultado = FILE_TAG_INEXISTENTE;
        goto cleanup;
    }

    if (stat(ruta_tag_destino, &st) == 0)
    {
        resultado = FILE_TAG_PREEXISTENTE;
        goto cleanup;
    }

    if (stat(ruta_file_destino, &st) != 0)
    {
        if (mkdir(ruta_file_destino, 0777) != 0)
        {
            resultado = ERROR_DESCONOCIDO;
            goto cleanup;
        }
    }

    metadata_origen = cargar_metadata(file_origen, tag_origen);
    if (metadata_origen == NULL)
    {
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    if (mkdir(ruta_tag_destino, 0777) != 0 || mkdir(ruta_logical_blocks_destino, 0777) != 0)
    {
        log_error(logger, "Error en TAG_FILE: No se pudo crear la estructura de directorios destino.");
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    for (int i = 0; i < list_size(metadata_origen->bloques); i++)
    {
        usleep(config_storage.retardo_acceso_a_bloque * 1000);

        if (path_bloque_fisico)
            free(path_bloque_fisico);
        if (path_nuevo_bloque_logico)
            free(path_nuevo_bloque_logico);

        int id_bloque_fisico = (int)(intptr_t)list_get(metadata_origen->bloques, i);

        path_bloque_fisico = generar_path_bloque_fisico(id_bloque_fisico);
        path_nuevo_bloque_logico = generar_path_bloque_logico(file_destino, tag_destino, i);

        if (link(path_bloque_fisico, path_nuevo_bloque_logico) != 0)
        {
            log_error(logger, "Error en TAG_FILE: Falló al recrear el hard link para el bloque %d. Error: %s", i, strerror(errno));
            resultado = ERROR_DESCONOCIDO;
            goto cleanup;
        }

        log_info(logger, "##%d - %s:%s Se agregó el hard link del bloque lógico %d al bloque físico %d.", query_id, file_destino, tag_destino, i, id_bloque_fisico);
    }

    if (copiar_archivo(ruta_metadata_origen, ruta_metadata_destino) != 0)
    {
        log_error(logger, "Error en TAG_FILE: Falló al copiar el archivo metadata.config.");
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    metadata_destino = cargar_metadata(file_destino, tag_destino);
    if (metadata_destino == NULL)
    {
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    metadata_destino->estado = WORK_IN_PROGRESS;
    escribir_metadata(file_destino, tag_destino, metadata_destino);

cleanup:
    free(ruta_file_origen);
    free(ruta_tag_origen);
    free(ruta_file_destino);
    free(ruta_tag_destino);
    free(ruta_logical_blocks_destino);
    free(ruta_metadata_origen);
    free(ruta_metadata_destino);
    free(path_bloque_fisico);
    free(path_nuevo_bloque_logico);

    if (metadata_origen)
        destruir_metadata(metadata_origen);
    if (metadata_destino)
        destruir_metadata(metadata_destino);

    if (mutex_origen != mutex_destino)
    {
        pthread_mutex_unlock(mutex_destino);
    }
    pthread_mutex_unlock(mutex_origen);

    return resultado;
}

RespuestaOperacionFS commit_tag(char *file_name, char *tag, uint32_t query_id)
{
    RespuestaOperacionFS resultado = OPERACION_OK;
    METADATA *metadata = NULL;
    t_config *config_index = NULL;
    char *hash = NULL;
    char *nombre_bloque_actual = NULL;
    void *contenido = NULL;

    pthread_mutex_t *mutex_file = obtener_mutex_de_file_tag(file_name, tag);
    pthread_mutex_lock(mutex_file);

    usleep(config_storage.retardo_operaciones * 1000);

    metadata = cargar_metadata(file_name, tag);
    if (metadata == NULL)
    {
        resultado = FILE_TAG_INEXISTENTE;
        goto cleanup;
    }

    if (metadata->estado == COMMITED)
    {
        resultado = OPERACION_OK;
        goto cleanup;
    }

    config_index = config_create(rutas_storage.ruta_blocks_hash_index);
    if (config_index == NULL)
    {
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    for (int i = 0; i < list_size(metadata->bloques); i++)
    {
        usleep(config_storage.retardo_acceso_a_bloque * 1000);

        int id_bloque_fisico_actual = (int)(intptr_t)list_get(metadata->bloques, i);

        if (i % 6 == 0)
            log_info(logger, "##%d - COMMIT %s:%s PROGRESO: Procesando bloque %d", query_id, file_name, tag, i);

        contenido = leer_contenido_bloque_fisico(id_bloque_fisico_actual);
        hash = crypto_md5(contenido, super_block.block_size);
        free(contenido);

        pthread_mutex_lock(&mutex_hashes);

        if (config_has_property(config_index, hash))
        {
            int id_bloque_existente = obtener_id_bloque_del_config(config_index, hash);

            if (id_bloque_fisico_actual != id_bloque_existente)
            {
                list_replace(metadata->bloques, i, (void *)(intptr_t)id_bloque_existente);

                pthread_mutex_lock(&mutex_bitmap);
                liberar_bloque_en_bitmap(query_id, id_bloque_fisico_actual);
                pthread_mutex_unlock(&mutex_bitmap);

                log_info(logger, "##%d - %s:%s Deduplicación: Bloque lógico %d pasa de físico %d a %d.", query_id, file_name, tag, i, id_bloque_fisico_actual, id_bloque_existente);
            }
        }
        else
        {
            nombre_bloque_actual = generar_nombre_bloque(id_bloque_fisico_actual);

            agregar_linea_al_indice_en_disco(hash, nombre_bloque_actual);
            config_set_value(config_index, hash, nombre_bloque_actual);

            free(nombre_bloque_actual);
        }

        pthread_mutex_unlock(&mutex_hashes);

        free(hash);
    }

    metadata->estado = COMMITED;
    escribir_metadata(file_name, tag, metadata);

cleanup:
    if (metadata)
        destruir_metadata(metadata);
    if (config_index)
        config_destroy(config_index);

    pthread_mutex_unlock(mutex_file);

    return resultado;
}

RespuestaOperacionFS escribir_bloque(char *file_name, char *tag, void *data, int id_bloque_logico, uint32_t query_id)
{
    RespuestaOperacionFS resultado = OPERACION_OK;
    METADATA *metadata = NULL;
    char *path_bloque_fisico_actual = NULL;
    char *path_nuevo_bloque_fisico = NULL;

    pthread_mutex_t *mutex_file = obtener_mutex_de_file_tag(file_name, tag);
    pthread_mutex_lock(mutex_file);

    usleep(config_storage.retardo_operaciones * 1000);

    if (data == NULL)
    {
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    metadata = cargar_metadata(file_name, tag);
    if (metadata == NULL)
    {
        resultado = FILE_TAG_INEXISTENTE;
        goto cleanup;
    }

    if (metadata->estado == COMMITED)
    {
        resultado = ESCRITURA_NO_PERMITIDA;
        goto cleanup;
    }

    if (id_bloque_logico < 0 || id_bloque_logico >= list_size(metadata->bloques))
    {
        resultado = LECTURA_O_ESCRITURA_FUERA_DE_LIMITE;
        goto cleanup;
    }

    usleep(config_storage.retardo_acceso_a_bloque * 1000);

    int id_bloque_fisico_actual = (int)(intptr_t)list_get(metadata->bloques, id_bloque_logico);
    path_bloque_fisico_actual = generar_path_bloque_fisico(id_bloque_fisico_actual);

    struct stat info_bloque;
    if (stat(path_bloque_fisico_actual, &info_bloque) != 0)
    {
        log_error(logger, "Escritura fallida: No se pudo obtener stat del bloque físico #%d.", id_bloque_fisico_actual);
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    if (info_bloque.st_nlink == 2 && id_bloque_fisico_actual != 0)
    {
        if (!escribir_bloque_fisico(path_bloque_fisico_actual, data))
        {
            resultado = ERROR_DESCONOCIDO;
            goto cleanup;
        }
    }
    else
    {
        pthread_mutex_lock(&mutex_bitmap);
        int id_nuevo_bloque_fisico = buscar_bloque_libre_en_bitmap();

        if (id_nuevo_bloque_fisico != -1)
        {
            marcar_bloque_ocupado_en_bitmap(query_id, id_nuevo_bloque_fisico);

            // log_info(logger, "##%d - Bloque Físico Reservado - Número de Bloque: %d", query_id, id_nuevo_bloque_fisico);
        }
        pthread_mutex_unlock(&mutex_bitmap);

        if (id_nuevo_bloque_fisico == -1)
        {
            resultado = ESPACIO_INSUFICIENTE;
            goto cleanup;
        }

        path_nuevo_bloque_fisico = generar_path_bloque_fisico(id_nuevo_bloque_fisico);

        if (escribir_bloque_fisico(path_nuevo_bloque_fisico, data))
        {
            list_replace(metadata->bloques, id_bloque_logico, (void *)(intptr_t)id_nuevo_bloque_fisico);

            escribir_metadata(file_name, tag, metadata);

            char *path_bloque_logico = generar_path_bloque_logico(file_name, tag, id_bloque_logico);
            if (unlink(path_bloque_logico) != 0)
            {
                log_error(logger, "Error al actualizar hard link (unlink) en CoW: %s", strerror(errno));
                resultado = ERROR_DESCONOCIDO;
                goto cleanup;
            }
            if (link(path_nuevo_bloque_fisico, path_bloque_logico) != 0)
            {
                log_error(logger, "Error al actualizar hard link (link) en CoW: %s", strerror(errno));
                resultado = ERROR_DESCONOCIDO;
                goto cleanup;
            }
            free(path_bloque_logico);
        }
        else
        {
            pthread_mutex_lock(&mutex_bitmap);
            liberar_bloque_en_bitmap(query_id, id_nuevo_bloque_fisico);
            pthread_mutex_unlock(&mutex_bitmap);

            resultado = ERROR_DESCONOCIDO;
            goto cleanup;
        }
    }

cleanup:
    free(path_bloque_fisico_actual);
    free(path_nuevo_bloque_fisico);
    if (metadata)
        destruir_metadata(metadata);

    pthread_mutex_unlock(mutex_file);

    return resultado;
}

RespuestaLecturaFS leer_bloque(char *file_name, char *tag, int bloque_logico)
{
    RespuestaLecturaFS respuesta;
    respuesta.res_cod_op = ERROR_DESCONOCIDO;
    respuesta.contenido = NULL;
    METADATA *metadata = NULL;

    pthread_mutex_t *mutex_file = obtener_mutex_de_file_tag(file_name, tag);
    pthread_mutex_lock(mutex_file);

    usleep(config_storage.retardo_operaciones * 1000);

    metadata = cargar_metadata(file_name, tag);

    if (metadata == NULL)
    {
        respuesta.res_cod_op = FILE_TAG_INEXISTENTE;
        goto cleanup;
    }

    if (bloque_logico < 0 || bloque_logico >= list_size(metadata->bloques))
    {
        respuesta.res_cod_op = LECTURA_O_ESCRITURA_FUERA_DE_LIMITE;
        goto cleanup;
    }

    int id_bloque_fisico = (int)(intptr_t)list_get(metadata->bloques, bloque_logico);

    usleep(config_storage.retardo_acceso_a_bloque * 1000);

    respuesta.contenido = leer_contenido_bloque_fisico(id_bloque_fisico);

    if (respuesta.contenido != NULL)
    {
        respuesta.res_cod_op = OPERACION_OK;
    }
    else
    {
        respuesta.res_cod_op = ERROR_DESCONOCIDO;
        log_error(logger, "Error al leer el contenido físico del bloque %d", id_bloque_fisico);
    }

cleanup:
    if (metadata)
        destruir_metadata(metadata);

    pthread_mutex_unlock(mutex_file);

    return respuesta;
}

RespuestaOperacionFS eliminar_tag(char *file_name, char *tag, uint32_t query_id)
{
    RespuestaOperacionFS resultado = OPERACION_OK;
    char *ruta_file_tag = NULL;
    char *ruta_prohibida = NULL;
    char *path_bloque_fisico = NULL;
    char *ruta_dir_file = NULL;
    METADATA *metadata = NULL;
    t_config *config_index = NULL;
    struct stat st = {0};

    pthread_mutex_t *mutex_file = obtener_mutex_de_file_tag(file_name, tag);
    pthread_mutex_lock(mutex_file);

    usleep(config_storage.retardo_operaciones * 1000);

    ruta_file_tag = string_from_format("%s/%s/%s", rutas_storage.ruta_files, file_name, tag);
    ruta_prohibida = string_from_format("%s/%s/%s", rutas_storage.ruta_files, "initial_file", "BASE");

    if (stat(ruta_file_tag, &st) != 0)
    {
        resultado = FILE_TAG_INEXISTENTE;
        goto cleanup;
    }

    if (strcmp(ruta_file_tag, ruta_prohibida) == 0)
    {
        log_error(logger, "No se puede eliminar el Tag 'initial_file:BASE'. Operación abortada.");
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    metadata = cargar_metadata(file_name, tag);
    if (metadata == NULL)
    {
        resultado = ERROR_DESCONOCIDO;
        goto cleanup;
    }

    config_index = config_create(rutas_storage.ruta_blocks_hash_index);

    for (int i = 0; i < list_size(metadata->bloques); i++)
    {
        usleep(config_storage.retardo_acceso_a_bloque * 1000);

        int id_bloque_fisico = (int)(intptr_t)list_get(metadata->bloques, i);

        if (path_bloque_fisico)
            free(path_bloque_fisico);
        path_bloque_fisico = generar_path_bloque_fisico(id_bloque_fisico);

        struct stat info_bloque;
        if (stat(path_bloque_fisico, &info_bloque) == 0)
        {
            // el st_link lo comparo con 2 ya que todavia no elimine el bloque logico como tal. Por ende, si fuera el ultimo que referencia al fisico, seria 1 del fisico + 1 del logico = 2
            if (info_bloque.st_nlink == 2 && id_bloque_fisico != 0)
            {
                if (config_index != NULL)
                {
                    void *contenido_bloque_fisico = leer_contenido_bloque_fisico(id_bloque_fisico);
                    char *hash = crypto_md5(contenido_bloque_fisico, super_block.block_size);
                    free(contenido_bloque_fisico);

                    pthread_mutex_lock(&mutex_hashes);
                    if (config_has_property(config_index, hash))
                    {
                        config_remove_key(config_index, hash);
                        config_save(config_index);
                    }
                    pthread_mutex_unlock(&mutex_hashes);
                    free(hash);
                }

                pthread_mutex_lock(&mutex_bitmap);
                liberar_bloque_en_bitmap(query_id, id_bloque_fisico);
                pthread_mutex_unlock(&mutex_bitmap);
            }
        }

        log_info(logger, "##%d - %s:%s Se eliminó el hard link del bloque lógico %d al bloque físico %d.", query_id, file_name, tag, i, id_bloque_fisico);
    }

    eliminar_directorio_recursivamente(ruta_file_tag);

    ruta_dir_file = string_from_format("%s/%s", rutas_storage.ruta_files, file_name);
    rmdir(ruta_dir_file);

cleanup:
    free(ruta_file_tag);
    free(ruta_prohibida);
    free(path_bloque_fisico);
    free(ruta_dir_file);
    if (metadata)
        destruir_metadata(metadata);
    if (config_index)
        config_destroy(config_index);

    pthread_mutex_unlock(mutex_file);

    return resultado;
}
