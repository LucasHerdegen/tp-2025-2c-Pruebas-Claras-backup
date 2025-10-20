#include "operaciones_fs.h"

// TODO: Ver como gestionar los locks

RespuestaOperacionFS crear_file(char *file_name, char *initial_tag)
{
    log_info(logger, "Creando archivo: %s con etiqueta inicial: %s", file_name, initial_tag);

    char *ruta_file = string_from_format("%s/%s", rutas_storage.ruta_files, file_name);

    struct stat st = {0};
    if (stat(ruta_file, &st) == 0)
    {
        log_error(logger, "Error al crear: El File '%s' ya existe.", file_name);
        free(ruta_file);
        return FILE_YA_EXISTE;
    }

    if (mkdir(ruta_file, 0777) != 0)
    {
        log_error(logger, "No se pudo crear el directorio del File '%s'. Error: %s", file_name, strerror(errno));
        free(ruta_file);
        return ERROR_DESCONOCIDO;
    }

    char *ruta_tag = string_from_format("%s/%s", ruta_file, initial_tag);
    char *ruta_logical_blocks = string_from_format("%s/logical_blocks", ruta_tag);
    char *ruta_metadata = string_from_format("%s/metadata.config", ruta_tag);

    if (mkdir(ruta_tag, 0777) != 0)
    {
        log_error(logger, "No se pudo crear el directorio del Tag '%s:%s'. Error: %s", file_name, initial_tag, strerror(errno));

        free(ruta_file);
        free(ruta_tag);
        free(ruta_logical_blocks);
        free(ruta_metadata);
        return ERROR_DESCONOCIDO;
    }

    if (mkdir(ruta_logical_blocks, 0777) != 0)
    {
        log_error(logger, "No se pudo crear el directorio logical_blocks. Error: %s", strerror(errno));

        free(ruta_file);
        free(ruta_tag);
        free(ruta_logical_blocks);
        free(ruta_metadata);
        return ERROR_DESCONOCIDO;
    }

    FILE *metadata_file = fopen(ruta_metadata, "w");
    if (metadata_file != NULL)
    {
        if (strcmp(file_name, "initial_file") == 0 && strcmp(initial_tag, "BASE") == 0)
        {
            fprintf(metadata_file, "TAMAÑO=%d\n", super_block.block_size);
            fprintf(metadata_file, "ESTADO=COMMITED\n");
            fprintf(metadata_file, "BLOCKS=[0]\n");

            char *path_bloque_fisico_cero = generar_path_bloque_fisico(0);
            char *path_bloque_logico_cero = string_from_format("%s/000000.dat", ruta_logical_blocks);

            if (link(path_bloque_fisico_cero, path_bloque_logico_cero) != 0)
            {
                log_error(logger, "Error al crear hard link del bloque 0 para 'initial_file:BASE'. Error: %s", strerror(errno));
            }

            free(path_bloque_fisico_cero);
            free(path_bloque_logico_cero);
            log_info(logger, "File '%s:%s' creado exitosamente y asignado al Bloque Fisico 0.", file_name, initial_tag);
        }
        else
        {
            fprintf(metadata_file, "TAMAÑO=0\nESTADO=WORK_IN_PROGRESS\nBLOCKS=[]\n");
            log_info(logger, "File '%s:%s' creado exitosamente.", file_name, initial_tag);
        }

        fclose(metadata_file);
    }
    else
    {
        log_error(logger, "No se pudo crear el archivo metadata.config. Error: %s", strerror(errno));
        free(ruta_file);
        free(ruta_tag);
        free(ruta_logical_blocks);
        free(ruta_metadata);
        return ERROR_DESCONOCIDO;
    }

    free(ruta_file);
    free(ruta_tag);
    free(ruta_logical_blocks);
    free(ruta_metadata);

    return OPERACION_OK;
}

RespuestaOperacionFS truncar_archivo(char *file_name, char *tag, uint32_t new_size)
{
    log_info(logger, "Iniciando truncado de '%s:%s' a %d bytes.", file_name, tag, new_size);

    METADATA *metadata = cargar_metadata(file_name, tag);
    if (metadata == NULL)
    {
        log_error(logger, "Truncado fallido: No se pudo encontrar el File:Tag '%s:%s'.", file_name, tag);
        return FILE_INEXISTENTE;
    }

    // validacion: no se puede truncar un archivo confirmado
    if (metadata->estado == COMMITED)
    {
        log_error(logger, "Truncado fallido: El Tag '%s:%s' está en estado COMMITED.", file_name, tag);
        destruir_metadata(metadata);
        return ESCRITURA_NO_PERMITIDA;
    }

    // validacion: El nuevo tamaño debe ser multiplo del tamanio de bloque
    if (new_size % super_block.block_size != 0)
    {
        log_error(logger, "Truncado fallido: El tamaño %d no es multiplo de %d.", new_size, super_block.block_size);
        destruir_metadata(metadata);
        return LECTURA_O_ESCRITURA_FUERA_DE_LIMITE;
    }

    int current_size = metadata->tamanio;
    int current_blocks = current_size / super_block.block_size;
    int target_blocks = new_size / super_block.block_size;

    if (target_blocks > current_blocks)
    {
        log_info(logger, "Agrandando de %d a %d bloques.", current_blocks, target_blocks);
        char *path_bloque_fisico_cero = generar_path_bloque_fisico(0);

        for (int i = current_blocks; i < target_blocks; i++)
        {
            char *path_nuevo_bloque_logico = generar_path_bloque_logico(file_name, tag, i);

            if (link(path_bloque_fisico_cero, path_nuevo_bloque_logico) != 0)
            {
                log_error(logger, "Error creando hard link para bloque logico %d. Error: %s", i, strerror(errno));
                break;
            }

            list_add(metadata->bloques, (void *)0);
            sleep(config_storage.retardo_acceso_a_bloque / 1000); // Retardo por acceso a bloque
            free(path_nuevo_bloque_logico);
        }
        free(path_bloque_fisico_cero);
    }
    else if (target_blocks < current_blocks)
    {
        log_info(logger, "Achicando de %d a %d bloques.", current_blocks, target_blocks);

        for (int i = current_blocks - 1; i >= target_blocks; i--)
        {
            int id_bloque_fisico = (int)(intptr_t)list_get(metadata->bloques, i);
            char *path_bloque_fisico = generar_path_bloque_fisico(id_bloque_fisico);
            char *path_bloque_logico = generar_path_bloque_logico(file_name, tag, i);

            struct stat info_bloque;
            if (stat(path_bloque_fisico, &info_bloque) == 0)
            {
                int link_count = info_bloque.st_nlink;
                if (remove(path_bloque_logico) == 0 && link_count == 1 && id_bloque_fisico != 0)
                {
                    // Si era el ultimo link y no es el bloque 0, se libera en el bitmap.
                    liberar_bloque_en_bitmap(id_bloque_fisico);
                }
            }

            list_remove(metadata->bloques, i);
            sleep(config_storage.retardo_acceso_a_bloque / 1000); // Retardo por acceso a bloque
            free(path_bloque_fisico);
            free(path_bloque_logico);
        }
    }

    metadata->tamanio = new_size;
    escribir_metadata(file_name, tag, metadata); // Actualiza el metadata.config

    log_info(logger, "Truncado de '%s:%s' finalizado. Nuevo tamanio: %d bytes.", file_name, tag, new_size);

    destruir_metadata(metadata);
    return OPERACION_OK;
}

// TODO: revisar esta función.
RespuestaOperacionFS tag_file(char *file_origen, char *tag_origen, char *file_destino, char *tag_destino)
{
    usleep(config_storage.retardo_operaciones * 1000);
    log_info(logger, "Iniciando TAG_FILE: '%s:%s' -> '%s:%s'",
             file_origen, tag_origen, file_destino, tag_destino);

    RespuestaOperacionFS resultado = OPERACION_OK;
    struct stat st = {0};

    // origen
    char *ruta_file_origen = string_from_format("%s/%s", rutas_storage.ruta_files, file_origen);
    char *ruta_tag_origen = string_from_format("%s/%s", ruta_file_origen, tag_origen);

    // destino
    char *ruta_file_destino = string_from_format("%s/%s", rutas_storage.ruta_files, file_destino);
    char *ruta_tag_destino = string_from_format("%s/%s", ruta_file_destino, tag_destino);

    // verifico si el file:tag origen existe
    if (stat(ruta_tag_origen, &st) != 0 || !S_ISDIR(st.st_mode))
    {
        log_error(logger, "Error en TAG_FILE: El Tag de origen '%s:%s' no existe.", file_origen, tag_origen);
        resultado = TAG_INEXISTENTE;
        goto liberar_rutas;
    }

    // verifico si el file:tag destino existe
    if (stat(ruta_tag_destino, &st) == 0 && S_ISDIR(st.st_mode))
    {
        log_error(logger, "Error en TAG_FILE: El Tag de destino '%s:%s' ya existe.", file_destino, tag_destino);
        resultado = FILE_YA_EXISTE;
        goto liberar_rutas;
    }

    if (strcmp(file_origen, file_destino) != 0)
    {
        if (stat(ruta_file_destino, &st) != 0)
        {
            if (mkdir(ruta_file_destino, 0777) != 0)
            {
                log_error(logger, "Error en TAG_FILE: No se pudo crear el directorio File destino '%s'.", file_destino);
                resultado = ERROR_DESCONOCIDO;
                goto liberar_rutas;
            }
            log_info(logger, "Directorio File destino '%s' creado.", file_destino);
        }
    }

    char *ruta_padre_destino = string_from_format("%s/%s", rutas_storage.ruta_files, file_destino);

    int res_copia = copiar_directorio(ruta_tag_origen, ruta_padre_destino);

    free(ruta_padre_destino);

    if (res_copia != 0)
    {
        log_error(logger, "Error en TAG_FILE: Falló la copia recursiva del directorio de Tag. system() retornó %d", res_copia);
        resultado = ERROR_DESCONOCIDO;

        goto liberar_rutas;
    }

    char *ruta_tag_copiado_temporal = string_from_format("%s/%s", ruta_file_destino, tag_origen);

    if (strcmp(tag_origen, tag_destino) != 0 || strcmp(file_origen, file_destino) != 0)
    {
        if (rename(ruta_tag_copiado_temporal, ruta_tag_destino) != 0)
        {
            log_error(logger, "Error en TAG_FILE: Falló el renombramiento de '%s' a '%s'.", ruta_tag_copiado_temporal, ruta_tag_destino);
            resultado = ERROR_DESCONOCIDO;
            free(ruta_tag_copiado_temporal);
            goto liberar_rutas;
        }
    }
    free(ruta_tag_copiado_temporal);

    METADATA *metadata_destino = cargar_metadata(file_destino, tag_destino);

    if (metadata_destino == NULL)
    {
        log_error(logger, "Error en TAG_FILE: No se pudo cargar el metadata del Tag destino '%s:%s' luego de la copia.", file_destino, tag_destino);
        resultado = ERROR_DESCONOCIDO;
        goto liberar_rutas;
    }

    metadata_destino->estado = WORK_IN_PROGRESS;
    escribir_metadata(file_destino, tag_destino, metadata_destino);
    destruir_metadata(metadata_destino);

    log_info(logger, "TAG_FILE de '%s:%s' a '%s:%s' finalizado exitosamente. Nuevo Tag en WORK_IN_PROGRESS.",
             file_origen, tag_origen, file_destino, tag_destino);

liberar_rutas:
    free(ruta_file_origen);
    free(ruta_tag_origen);
    free(ruta_file_destino);
    free(ruta_tag_destino);

    return resultado;
}

RespuestaOperacionFS commit_tag(char *file_name, char *tag)
{
    METADATA *metadata = cargar_metadata(file_name, tag);

    if (metadata == NULL)
    {
        return FILE_INEXISTENTE;
    }

    if (metadata->estado == COMMITED)
    {
        log_info(logger, "El Tag '%s:%s' ya está commiteado. No se realiza ninguna acción.", file_name, tag);
        destruir_metadata(metadata);
        return OPERACION_OK;
    }

    log_info(logger, "Iniciando COMMIT para '%s:%s'...", file_name, tag);
    t_config *config_index = config_create(rutas_storage.ruta_blocks_hash_index);

    for (int i = 0; i < list_size(metadata->bloques); i++)
    {
        int id_bloque_fisico_actual = (int)(intptr_t)list_get(metadata->bloques, i);

        void *contenido = leer_contenido_bloque_fisico(id_bloque_fisico_actual);
        sleep(config_storage.retardo_acceso_a_bloque / 1000);

        char *hash = crypto_md5(contenido, super_block.block_size);
        free(contenido);

        if (config_has_property(config_index, hash))
        {
            int id_bloque_existente = obtener_id_bloque_del_config(config_index, hash);
            if (id_bloque_fisico_actual != id_bloque_existente)
            {
                list_replace(metadata->bloques, i, &id_bloque_existente);
                liberar_bloque_en_bitmap(id_bloque_fisico_actual);
                log_info(logger, "Deduplicación: Bloque lógico %d reasignado de %d a %d.", i, id_bloque_fisico_actual, id_bloque_existente);
            }
        }
        else
        {
            char *nombre_bloque_actual = generar_nombre_bloque(id_bloque_fisico_actual);
            agregar_linea_al_indice_en_disco(hash, nombre_bloque_actual);
            config_set_value(config_index, hash, nombre_bloque_actual);
            free(nombre_bloque_actual);
        }
        free(hash);
    }

    metadata->estado = COMMITED;
    escribir_metadata(file_name, tag, metadata);
    destruir_metadata(metadata);
    config_destroy(config_index);

    log_info(logger, "COMMIT de '%s:%s' finalizado exitosamente.", file_name, tag);
    return OPERACION_OK;
}

RespuestaOperacionFS escribir_bloque(char *file_name, char *tag, void *data, int id_bloque_logico)
{
    usleep(config_storage.retardo_operaciones * 1000);

    if (data == NULL)
        return ERROR_DESCONOCIDO;

    bool existe = existe_file_tag(file_name, tag);
    if (!existe)
        return TAG_INEXISTENTE;

    METADATA *metadata = cargar_metadata(file_name, tag);

    if (metadata == NULL)
        return ERROR_DESCONOCIDO;

    if (metadata->estado == COMMITED)
    {
        destruir_metadata(metadata);
        return ESCRITURA_NO_PERMITIDA;
    }

    if (id_bloque_logico < 0 || id_bloque_logico >= list_size(metadata->bloques))
    {
        log_error(logger, "Escritura fallida: Bloque lógico #%d fuera de límites para '%s:%s'.", id_bloque_logico, file_name, tag);
        destruir_metadata(metadata);
        return LECTURA_O_ESCRITURA_FUERA_DE_LIMITE;
    }

    int id_bloque_fisico_actual = (int)(intptr_t)list_get(metadata->bloques, id_bloque_logico);
    char *path_bloque_fisico_actual = generar_path_bloque_fisico(id_bloque_fisico_actual);

    struct stat info_bloque;
    if (stat(path_bloque_fisico_actual, &info_bloque) != 0)
    {
        log_error(logger, "Escritura fallida: No se pudo obtener información del bloque físico #%d.", id_bloque_fisico_actual);
        free(path_bloque_fisico_actual);
        destruir_metadata(metadata);
        return ERROR_DESCONOCIDO;
    }
    usleep(config_storage.retardo_acceso_a_bloque * 1000);

    RespuestaOperacionFS resultado = OPERACION_OK;

    if (info_bloque.st_nlink == 1)
    {
        // escribir bloque fisico original
        if (!escribir_bloque_fisico(path_bloque_fisico_actual, data))
        {
            resultado = ERROR_DESCONOCIDO;
        }
    }
    else
    {
        int id_nuevo_bloque_fisico = buscar_bloque_libre_en_bitmap();

        if (id_nuevo_bloque_fisico == -1)
        {
            resultado = ESPACIO_INSUFICIENTE;
        }
        else
        {
            marcar_bloque_ocupado_en_bitmap(id_nuevo_bloque_fisico);
            char *path_nuevo_bloque_fisico = generar_path_bloque_fisico(id_nuevo_bloque_fisico);

            if (escribir_bloque_fisico(path_nuevo_bloque_fisico, data))
            {
                list_replace(metadata->bloques, id_bloque_logico, (void *)(intptr_t)id_nuevo_bloque_fisico);
                escribir_metadata(file_name, tag, metadata);
                log_info(logger, "Bloque lógico #%d ahora apunta al nuevo bloque físico #%d.", id_bloque_logico, id_nuevo_bloque_fisico);
            }
            else
            {
                liberar_bloque_en_bitmap(id_nuevo_bloque_fisico);
                resultado = ERROR_DESCONOCIDO;
            }
            free(path_nuevo_bloque_fisico);
        }
    }

    free(path_bloque_fisico_actual);
    destruir_metadata(metadata);

    return resultado;
}

RespuestaLecturaFS leer_bloque(char *file_name, char *tag, int bloque_logico)
{
    RespuestaLecturaFS respuesta;
    respuesta.res_cod_op = ERROR_DESCONOCIDO;
    respuesta.contenido = NULL;
    sleep(config_storage.retardo_acceso_a_bloque / 1000);

    METADATA *metadata = cargar_metadata(file_name, tag);

    if (metadata == NULL)
    {
        respuesta.res_cod_op = FILE_INEXISTENTE;
        return respuesta;
    }

    log_info(logger, "Metricas: bloque logico solicitado: %d, cantidad de bloques en el file: %d", bloque_logico, list_size(metadata->bloques));

    if (bloque_logico < 0 || bloque_logico >= list_size(metadata->bloques))
    {
        destruir_metadata(metadata);
        respuesta.res_cod_op = LECTURA_O_ESCRITURA_FUERA_DE_LIMITE;
        log_error(logger, "Lectura fallida: Bloque lógico #%d fuera de límites para '%s:%s'.", bloque_logico, file_name, tag);
        return respuesta;
    }

    int id_bloque_fisico = (int)(intptr_t)list_get(metadata->bloques, bloque_logico);

    respuesta.res_cod_op = OPERACION_OK;
    respuesta.contenido = leer_contenido_bloque_fisico(id_bloque_fisico);

    destruir_metadata(metadata);

    return respuesta;
}

RespuestaOperacionFS eliminar_tag(char *file_name, char *tag)
{
    usleep(config_storage.retardo_operaciones * 1000);

    char *ruta_file_tag = string_from_format("%s/%s/%s", rutas_storage.ruta_files, file_name, tag);
    struct stat st = {0};

    if (stat(ruta_file_tag, &st) != 0)
    {
        free(ruta_file_tag);
        return TAG_INEXISTENTE;
    }
    char *ruta_prohibida = string_from_format("%s/%s/%s", rutas_storage.ruta_files, "initial_file", "BASE");

    if (strcmp(ruta_file_tag, ruta_prohibida) == 0)
    {
        log_error(logger, "No se puede eliminar el Tag 'initial_file:BASE'. Operación abortada.");
        free(ruta_file_tag);
        free(ruta_prohibida);
        return ERROR_DESCONOCIDO;
    }

    METADATA *metadata = cargar_metadata(file_name, tag);

    if (metadata == NULL)
    {
        free(ruta_file_tag);
        free(ruta_prohibida);
        return ERROR_DESCONOCIDO;
    }

    for (int i = 0; i < list_size(metadata->bloques); i++)
    {
        int id_bloque_fisico = (int)(intptr_t)list_get(metadata->bloques, i);
        char *path_bloque_fisico = generar_path_bloque_fisico(id_bloque_fisico);

        struct stat info_bloque;
        if (stat(path_bloque_fisico, &info_bloque) == 0)
        {
            if (info_bloque.st_nlink == 1 && id_bloque_fisico != 0)
            {
                liberar_bloque_en_bitmap(id_bloque_fisico);
            }
        }

        free(path_bloque_fisico);
        usleep(config_storage.retardo_acceso_a_bloque * 1000);
    }

    eliminar_directorio_recursivamente(ruta_file_tag);
    log_info(logger, "Tag '%s:%s' eliminado exitosamente.", file_name, tag);
    destruir_metadata(metadata);
    free(ruta_file_tag);

    return OPERACION_OK;
}
