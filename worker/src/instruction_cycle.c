#include "instruction_cycle.h"
#include "memory.h"

char* fetchear_proxima_instruccion(char* path, uint32_t pc)
{
    FILE* archivo_query = fopen(format_path(config_worker.path_scripts, path), "r");

    if (!archivo_query)
    {
        log_error(logger, "No se encontró el archivo de query: %s", path);
        exit(EXIT_FAILURE);
    }

    char* buffer = NULL;
    size_t bf_size = 0;
    ssize_t length = 0;

    for (uint32_t i = 0; i <= pc; ++i)
    {
        length = getline(&buffer, &bf_size, archivo_query);
        if (length == -1)
        {
            log_error(logger, "Error al leer línea %u del archivo %s", pc, path);
            fclose(archivo_query);
            exit(EXIT_FAILURE);
        }
    }

    // Eliminar posibles saltos de línea (\n o \r\n)
    while (length > 0 && (buffer[length - 1] == '\n' || buffer[length - 1] == '\r'))
        buffer[--length] = '\0';

    fclose(archivo_query);

    return buffer;
}


Instruccion decode(char* linea)
{
    Instruccion inst = inicializar_intruccion();
    int cant_tokens;
    char** tokens = parsear_cadena(linea, " ", &cant_tokens);
    inst.tipo_instruccion = convert_string_to_tipoInstruccion(tokens[0]);
    char** file_tag = NULL;
    char** file_tag_destino = NULL;

    switch (inst.tipo_instruccion)
    {
        case CREATE_FILE:
            file_tag = parsear_cadena(tokens[1], ":", NULL);
            inst.archivo = strdup(file_tag[0]);
            inst.tag = strdup(file_tag[1]);
            break;

        case TRUNCATE_FILE:
            file_tag = parsear_cadena(tokens[1], ":", NULL);
            inst.archivo = strdup(file_tag[0]);
            inst.tag = strdup(file_tag[1]);
            inst.tamanio = (uint32_t)atoi(tokens[2]);
            break;

        case WRITE_FILE:
            file_tag = parsear_cadena(tokens[1], ":", NULL);
            inst.archivo = strdup(file_tag[0]);
            inst.tag = strdup(file_tag[1]);
            inst.dir_base = (uint32_t)atoi(tokens[2]);
            inst.contenido = strdup(tokens[3]);
            break;

        case READ_FILE:
            file_tag = parsear_cadena(tokens[1], ":", NULL);
            inst.archivo = strdup(file_tag[0]);
            inst.tag = strdup(file_tag[1]);
            inst.dir_base = (uint32_t)atoi(tokens[2]);
            inst.tamanio = (uint32_t)atoi(tokens[3]);
            break;

        case TAG_FILE:
            file_tag = parsear_cadena(tokens[1], ":", NULL);
            inst.archivo = strdup(file_tag[0]);
            inst.tag = strdup(file_tag[1]);
            file_tag_destino = parsear_cadena(tokens[2], ":", NULL);
            inst.archivo_destino = strdup(file_tag_destino[0]);
            inst.tag_destino = strdup(file_tag_destino[1]);
            break;

        case COMMIT_FILE:
            file_tag = parsear_cadena(tokens[1], ":", NULL);
            inst.archivo = strdup(file_tag[0]);
            inst.tag = strdup(file_tag[1]);
            break;

        case FLUSH_FILE:
            file_tag = parsear_cadena(tokens[1], ":", NULL);
            inst.archivo = strdup(file_tag[0]);
            inst.tag = strdup(file_tag[1]);
            break;

        case DELETE_FILE:
            file_tag = parsear_cadena(tokens[1], ":", NULL);
            inst.archivo = strdup(file_tag[0]);
            inst.tag = strdup(file_tag[1]);
            break;

        case END_FILE:
            break;

        default:
            log_info(logger, "Default");
            break; 
    }

    liberar_tokens(tokens);
    liberar_tokens(file_tag);
    liberar_tokens(file_tag_destino);

    return inst;
}

void execute(Instruccion inst, uint32_t qid)
{
    t_paquete* paquete = crear_paquete();
    t_list* storage_response = NULL;
    int res;
    int err;
    int cod;
    bool operation_result;
    
    agregar_a_paquete(paquete, &qid, sizeof(uint32_t));

    if (motivo_finalizacion == NULL)
        motivo_finalizacion = strdup("Fin de instrucciones");

    switch (inst.tipo_instruccion)
    {
        case CREATE_FILE:
            paquete->codigo_operacion = CREATE;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);

            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger, "Se ha desconectado Storage... Terminando.");
                log_error(logger, "CREATE %s:%s", inst.archivo, inst.tag); 
                exit(EXIT_FAILURE);
            }

            cod = recibir_operacion(socket_storage);
            if (cod != CREATE_RESPONSE)
            {
                log_error(logger, "Error: código de operación [%d] inesperado de Storage", cod);
                exit(EXIT_FAILURE);
            }

            storage_response = recibir_paquete(socket_storage);
            operation_result = *(bool*)list_get(storage_response, 0);
            list_destroy_and_destroy_elements(storage_response, free);

            if (!operation_result)
            {
                log_error(logger, "Error: Storage falló en CREATE %s:%s.", inst.archivo, inst.tag);

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en CREATE");

                hay_que_ejecutar = false;
                end = true;
                return;
            }

            err = crear_filetag(inst.archivo, inst.tag);
            if (err != SUCCESS)
            {
                log_error(logger, "Ocurrio un error a la hora de crear un archivo:tag");
                log_error(logger, "CREATE %s:%s", inst.archivo, inst.tag); 
                exit(EXIT_FAILURE);
            }

            log_info(logger,
                "FileTag creado: %s:%s. Cantidad de File:Tags: %d",
                inst.archivo, inst.tag, list_size(file_tags));

            break;

        case TRUNCATE_FILE:
            paquete->codigo_operacion = TRUNCATE;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);
            agregar_a_paquete(paquete, &(inst.tamanio), sizeof(uint32_t));

            if (inst.tamanio % tam_pagina != 0)
            {
                log_warning(logger, "Tamaño a truncar no multiplo del tamaño de página");
                eliminar_paquete(paquete);

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en TRUNCATE");
                
                hay_que_ejecutar = false;
                end = true;
                return;
            }

            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger, "Se ha desconectado Storage... Terminando.");
                log_error(logger, "TRUNCATE %s:%s %u", inst.archivo, inst.tag, inst.tamanio); 
                exit(EXIT_FAILURE);
            }

            cod = recibir_operacion(socket_storage);
            if (cod != TRUNCATE_RESPONSE)
            {
                log_error(logger, "Error: código de operación [%d] inesperado de Storage", cod);
                exit(EXIT_FAILURE);
            }

            storage_response = recibir_paquete(socket_storage);
            operation_result = *(bool*)list_get(storage_response, 0);

            list_destroy_and_destroy_elements(storage_response, free);

            if (!operation_result)
            {
                log_error(logger, "Error: Storage falló en TRUNCATE %s:%s.", inst.archivo, inst.tag);

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en TRUNCATE");

                hay_que_ejecutar = false;
                end = true;
                return;
            }

            err = truncate_file(inst.archivo, inst.tag, inst.tamanio, qid);
            if (err != SUCCESS)
            {
                log_error(logger, "Error interno al truncar archivo en memoria."); 
                exit(EXIT_FAILURE);
            }

            break;

        case WRITE_FILE:         
            err = write_file(inst.archivo, inst.tag, inst.dir_base, inst.contenido, strlen(inst.contenido), qid);
            
            if (err != SUCCESS)
            {
                log_error(logger, "Ocurrio un error a la hora de escribir un archivo");
                log_error(logger, "WRITE %s:%s %d %s", inst.archivo, inst.tag, inst.dir_base, inst.contenido);

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en WRITE");

                hay_que_ejecutar = false;
                end = true;
                return; 
            }

            log_info(logger,
                "## Query %u: Acción: ESCRIBIR - Dirección Física: %u - Valor: %s",
                qid, inst.dir_base, inst.contenido);

            break;

        case READ_FILE:
            char* buffer = malloc(inst.tamanio + 1);
            err = read_file(inst.archivo, inst.tag, inst.dir_base, buffer, inst.tamanio, qid);
            buffer[inst.tamanio] = '\0';

            if (err != SUCCESS)
            {
                free(buffer);
                log_error(logger, "Ocurrio un error a la hora de leer un archivo");
                log_error(logger, "READ %s:%s %d %d", inst.archivo, inst.tag, inst.dir_base, inst.tamanio);

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en READ");

                hay_que_ejecutar = false;
                end = true;
                return; 
            }

            t_paquete* paquete_master = crear_paquete();
            paquete_master->codigo_operacion = LECTURA_QUERY; 
            agregar_a_paquete(paquete_master, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete_master, inst.tag, strlen(inst.tag) + 1);
            agregar_a_paquete(paquete_master, buffer, inst.tamanio + 1);

            res = enviar_paquete(paquete_master, socket_master_escucha);
            eliminar_paquete(paquete_master);
            
            if (res < 0)
            {
                log_error(logger, "Se desconecto master");
                log_error(logger, "READ %s:%s %d %d", inst.archivo, inst.tag, inst.dir_base, inst.tamanio);
                exit(EXIT_FAILURE); 
            }

            eliminar_paquete(paquete);

            log_info(logger,
                "## Query %u: Acción: LEER - Dirección Física: %u - Valor: %s",
                qid, inst.dir_base, buffer);

            free(buffer);

            break;

        case TAG_FILE:
            paquete->codigo_operacion = TAG;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);
            agregar_a_paquete(paquete, inst.archivo_destino,strlen(inst.archivo_destino) + 1);
            agregar_a_paquete(paquete, inst.tag_destino,strlen(inst.tag_destino) + 1);

            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger,
                    "Se ha desconectado Storage... Terminando. TAG %s:%s -> %s:%s",
                    inst.archivo, inst.tag,
                    inst.archivo_destino, inst.tag_destino);
                exit(EXIT_FAILURE);
            }

            cod = recibir_operacion(socket_storage);
            if (cod != TAG_RESPONSE)
            {
                log_error(logger, "Error: código de operación [%d] inesperado de Storage", cod);
                exit(EXIT_FAILURE);
            }

            storage_response = recibir_paquete(socket_storage);
            operation_result = *(bool*)list_get(storage_response, 0);

            list_destroy_and_destroy_elements(storage_response, free);

            if (!operation_result)
            {
                log_error(logger, "Error: Storage falló en TAG.");

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en TAG");

                hay_que_ejecutar = false;
                end = true;
                return;
            }

            err = tag_file(inst.archivo, inst.tag, inst.archivo_destino, inst.tag_destino, qid);
            if (err != SUCCESS)
            {
                log_error(logger, "Ocurrio un error a la hora de crear la estructura administrativa para el TAG destino");
                exit(EXIT_FAILURE);
            }
            
            log_info(logger, "FileTag destino creado localmente: %s:%s", inst.archivo_destino, inst.tag_destino);

            break;

        case COMMIT_FILE:
            err = flush_file(inst.archivo, inst.tag, qid);
            if (err != SUCCESS)
            {
                log_error(logger, "Error en flush implícito para COMMIT de %s:%s", inst.archivo, inst.tag);

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en FLUSH");

                hay_que_ejecutar = false;
                end = true;
                return;
            }
            
            paquete->codigo_operacion = COMMIT;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);

            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger, "Se ha desconectado Storage... Terminando.");
                log_error(logger, "COMMIT %s:%s", inst.archivo, inst.tag);
                exit(EXIT_FAILURE);
            }

            cod = recibir_operacion(socket_storage);
            if (cod != COMMIT_RESPONSE)
            {
                log_error(logger, "Error: código de operación [%d] inesperado de Storage", cod);
                exit(EXIT_FAILURE);
            }

            storage_response = recibir_paquete(socket_storage);
            operation_result = *(bool*)list_get(storage_response, 0);

            list_destroy_and_destroy_elements(storage_response, free);

            if (!operation_result)
            {
                log_error(logger, "Error: Storage rechazó el COMMIT de %s:%s.", inst.archivo, inst.tag);

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en COMMIT");

                hay_que_ejecutar = false;
                end = true;
                return;
            }

            break;

        case FLUSH_FILE:
            err = flush_file(inst.archivo, inst.tag, qid);
            if (err != SUCCESS)
            {
                log_error(logger, "Error a la hora de flushear %s:%s", inst.archivo, inst.tag);

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en FLUSH");

                hay_que_ejecutar = false;
                end = true;
                return;
            }

            break;

        case DELETE_FILE:
            err = flush_file(inst.archivo, inst.tag, qid);
            if (err != SUCCESS) 
                log_warning(logger, "Error en flush implícito de DELETE. Continuando intento de borrado...");
            
            paquete->codigo_operacion = DELETE;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);

            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger, "Se ha desconectado Storage... Terminando.");
                log_error(logger, "DELETE %s:%s", inst.archivo, inst.tag); 
                exit(EXIT_FAILURE);
            }

            cod = recibir_operacion(socket_storage);
            if (cod != DELETE_RESPONSE)
            {
                log_error(logger, "Error: código de operación [%d] inesperado de Storage", cod);
                exit(EXIT_FAILURE);
            }
            
            storage_response = recibir_paquete(socket_storage);
            operation_result = *(bool*)list_get(storage_response, 0);

            list_destroy_and_destroy_elements(storage_response, free);

            if (!operation_result)
            {
                log_error(logger, "Error: Storage no pudo eliminar %s:%s.", inst.archivo, inst.tag);

                if (motivo_finalizacion) free(motivo_finalizacion);
                motivo_finalizacion = strdup("Error en DELETE");

                hay_que_ejecutar = false;
                end = true;
                return;
            }
            
            err = delete_filetag(inst.archivo, inst.tag, qid);
            if (err != SUCCESS)
            {
                log_error(logger, "Error: no se pudo borrar %s:%s de memoria interna.", inst.archivo, inst.tag);
                exit(EXIT_FAILURE);
            } 

            break;

        case END_FILE:
            eliminar_paquete(paquete);
            hay_que_ejecutar = false;

            break;

        default:
            eliminar_paquete(paquete);
            log_info(logger, "Default");

            break; 
    }
}

Instruccion inicializar_intruccion()
{
    Instruccion inst;
    inst.archivo = NULL;
    inst.archivo_destino = NULL;
    inst.contenido =  NULL;
    inst.dir_base = 0;
    inst.tag = NULL;
    inst.tag_destino = NULL;
    inst.tamanio = 0;
    inst.tipo_instruccion = END_FILE;

    return inst;
}

TipoInstruccion convert_string_to_tipoInstruccion(char* cadena)
{
    if (strcmp(cadena, "CREATE") == 0)
        return CREATE_FILE;
    else if (strcmp(cadena, "TRUNCATE") == 0)
        return TRUNCATE_FILE;
    else if (strcmp(cadena, "WRITE") == 0)
        return WRITE_FILE;
    else if (strcmp(cadena, "READ") == 0)
        return READ_FILE;
    else if (strcmp(cadena, "TAG") == 0)
        return TAG_FILE;
    else if (strcmp(cadena, "COMMIT") == 0)
        return COMMIT_FILE;
    else if (strcmp(cadena, "FLUSH") == 0)
        return FLUSH_FILE;
    else if (strcmp(cadena, "DELETE") == 0)
        return DELETE_FILE;
    else
        return END_FILE;
}

char* convert_tipoInstruccion_to_string(TipoInstruccion tipoDeIntruccion)
{
    switch (tipoDeIntruccion)
    {
        case CREATE_FILE:
            return "CREATE";
        case TRUNCATE_FILE:
            return "TRUNCATE";
        case WRITE_FILE:
            return "WRITE";
        case READ_FILE:
            return "READ";
        case TAG_FILE:
            return "TAG";
        case COMMIT_FILE:
            return "COMMIT";
        case FLUSH_FILE:
            return "FLUSH";
        case DELETE_FILE:
            return "DELETE";
        case END_FILE:
            return "END";
        default:
            return "?";
    }
}

void destruir_instruccion(Instruccion *inst)
{
    if (inst->archivo) free(inst->archivo);
    if (inst->tag) free(inst->tag);
    if (inst->archivo_destino) free(inst->archivo_destino);
    if (inst->tag_destino) free(inst->tag_destino);
    if (inst->contenido) free(inst->contenido);
}
