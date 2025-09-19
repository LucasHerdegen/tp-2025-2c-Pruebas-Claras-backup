#include "master.h"

void iniciar_interrupt()
{
    pthread_t hilo_interrupt;
    int res = pthread_create(&hilo_interrupt, NULL, registrar_interrupciones, NULL);

    if (res != 0)
    {
        log_error(logger, "Error al crear el hilo interrupt");
        exit(EXIT_FAILURE);
    }

    pthread_detach(hilo_interrupt);
}

void* registrar_interrupciones()
{
    int cod_op;
    t_list* master_data;

    while (true)
    {
        cod_op = recibir_operacion(socket_master_interrupt);

        switch (cod_op)
        {
            case DESALOJO_QUERY:
                hay_interrupcion = true;
                master_data = recibir_paquete(socket_master_interrupt);
                uint32_t qid = *(uint32_t*)list_get(master_data, 0);
                log_info(logger, "## Query %u: Desalojada por pedido del Master", qid);
                list_destroy_and_destroy_elements(master_data, free);

                break;
                
            case -1:
                log_error(logger, "Master se desconectó... Terminando Worker.");
                exit(EXIT_FAILURE);

                break;

            default:
                log_warning(logger, "????");

                break;
        }
    }
}

void manejar_master()
{
    while (true)
    {
        int cod_op = recibir_operacion(socket_master_escucha);

        if (cod_op == EJECUCION_QUERY)
        {
            t_list* master_data = recibir_paquete(socket_master_escucha);

            char* path = strdup((char*)list_get(master_data, 0));
            uint32_t qid = *(uint32_t*)list_get(master_data, 1);
            uint32_t pc = *(uint32_t*)list_get(master_data, 2);

            list_destroy_and_destroy_elements(master_data, free);

            log_info(logger, "## Query %u: Se recibe la Query. El path de operaciones es: %s",
                    qid, path);
            
            hay_que_ejecutar = true;
            
            manejar_ejecucion(path, qid, pc);
        }
        else if (cod_op == -1)
        {
            log_error(logger, "## Se desconectó Master... Terminando.");
            exit(EXIT_FAILURE);
        }
    }
}

void manejar_ejecucion(char* path, uint32_t qid, uint32_t pc)
{
    while (hay_que_ejecutar)
    {
        char* instruccion_cadena = fetchear_proxima_instruccion(path, pc);

        log_info(logger, "## Query %u: FETCH - Program Counter: %u - %s", qid, pc, instruccion_cadena);

        Instruccion instruccion = decode(instruccion_cadena);

        execute(instruccion);

        log_info(logger, "## Query %u: - Instrucción realizada: %s",
            qid, convert_tipoInstruccion_to_string(instruccion.tipo_instruccion));

        if (hay_interrupcion)
        {
            hay_que_ejecutar = false;
            hay_interrupcion = false;
        }

        pc++;
    }

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = FINALIZACION_QUERY;
    agregar_a_paquete(paquete, path, strlen(path) + 1);
    enviar_paquete(paquete, socket_master_escucha);
    eliminar_paquete(paquete);
}

char* fetchear_proxima_instruccion(char* path, uint32_t pc)
{
    FILE* archivo_query = fopen(format_path(config_worker.path_scripts, path), "r");

    if (!archivo_query)
    {
        log_error(logger, "No se encontro el archivo de query");
        exit(EXIT_FAILURE);
    }

    char* buffer = NULL;
    size_t bf_size = 0;
    size_t length = 0;

    for (int i = 0; i <= pc; ++i)
        length = getline(&buffer, &bf_size, archivo_query);

    if (buffer[length] == '\n')
    {
        length = length - 1;
        buffer[length] = 0;
    }

    fclose(archivo_query);

    usleep(config_worker.retardo_memoria * 1000);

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

void execute(Instruccion inst)
{
    t_paquete* paquete = NULL;
    int res;
    int err;

    switch (inst.tipo_instruccion)
    {
        case CREATE_FILE:
            log_info(logger, "Create");
/*
            paquete = crear_paquete();
            paquete->codigo_operacion = CREATE;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);

            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger, "Se ha desconectado Storage... Terminando.");
                exit(EXIT_FAILURE);
            }

            err = crear_filetag(inst.archivo, inst.tag);

            if (err != SUCCESS)
            {
                log_error(logger, "Algo salió mal durante la creación de un archivo...Terminando,");
                exit(EXIT_FAILURE);
            }

            log_info(logger, "FileTag creado: %s:%s", inst.archivo, inst.tag);
*/
            break;

        case TRUNCATE_FILE:
            log_info(logger, "Truncate");
/*
            paquete = crear_paquete();
            paquete->codigo_operacion = TRUNCATE;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);
            agregar_a_paquete(paquete, &(inst.tamanio), sizeof(uint32_t));

            if (inst.tamanio % tam_pagina != 0)
            {
                log_warning(logger, "Tamaño a truncar no multiplo del tamaño de página");
                break;
            }

            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger, "Se ha desconectado Storage... Terminando.");
                exit(EXIT_FAILURE);
            }

            err = truncate_file(inst.archivo, inst.tag, inst.tamanio);

            if (err != SUCCESS)
            {
                log_error(logger, "Algo salió mal durante la truncación de un archivo... Terminando.");
                exit(EXIT_FAILURE);
            }
*/            
            break;

        case WRITE_FILE:
            log_info(logger, "Write");
            break;

        case READ_FILE:
            log_info(logger, "Read");
            break;

        case TAG_FILE:
            log_info(logger, "Tag");
/*
            paquete = crear_paquete();
            paquete->codigo_operacion = TAG;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);
            agregar_a_paquete(paquete, inst.archivo_destino, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag_destino, strlen(inst.tag) + 1);
            
            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger, "Se ha desconectado Storage... Terminando.");
                exit(EXIT_FAILURE);
            }
*/
            break;

        case COMMIT_FILE:
            log_info(logger, "Commit");
/*
            paquete = crear_paquete();
            paquete->codigo_operacion = COMMIT;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);

            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger, "Se ha desconectado Storage... Terminando.");
                exit(EXIT_FAILURE);
            }
*/
            break;

        case FLUSH_FILE:
            log_info(logger, "Flush");
            break;

        case DELETE_FILE:
            log_info(logger, "Delete");
/*
            paquete = crear_paquete();
            paquete->codigo_operacion = DELETE;
            agregar_a_paquete(paquete, inst.archivo, strlen(inst.archivo) + 1);
            agregar_a_paquete(paquete, inst.tag, strlen(inst.tag) + 1);

            res = enviar_paquete(paquete, socket_storage);
            eliminar_paquete(paquete);

            if (res < 0)
            {
                log_error(logger, "Se ha desconectado Storage... Terminando.");
                exit(EXIT_FAILURE);
            }
*/            
            break;

        case END_FILE:
            log_info(logger, "End");
            hay_que_ejecutar = false;
            break;

        default:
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

char** parsear_cadena(const char* cadena, const char* delimitador, int* cantidad_tokens)
{
    char* copia = strdup(cadena);

    if (!copia) return NULL;

    int capacidad = 10;
    char** resultado = malloc(capacidad * sizeof(char*));

    if (!resultado) {
        free(copia);
        return NULL;
    }

    int count = 0;
    char* token = strtok(copia, delimitador);

    while (token)
    {
        if (count >= capacidad)
        {
            capacidad *= 2;
            char** temp = realloc(resultado, capacidad * sizeof(char*));

            if (!temp)
            {
                for (int i = 0; i < count; i++) free(resultado[i]);
                free(resultado);
                free(copia);
                return NULL;
            }

            resultado = temp;
        }

        resultado[count++] = strdup(token);
        token = strtok(NULL, delimitador);
    }

    resultado[count] = NULL;

    if (cantidad_tokens)
        *cantidad_tokens = count;

    free(copia);
    
    return resultado;
}

void liberar_tokens(char** tokens)
{
    if (!tokens)
        return;

    for (int i = 0; tokens[i] != NULL; i++)
        free(tokens[i]);
    
    free(tokens);
}