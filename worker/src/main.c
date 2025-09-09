#include "main.h"

int main(int argc, char* argv[])
{
    if (argc != 3)
    {
        perror("Parámetros insuficientes.");
        exit(EXIT_FAILURE);
    }
    
    char* config_file = strdup(argv[1]);
    uint32_t id = (uint32_t)atoi(argv[2]);

    iniciar_worker(config_file);

    iniciar_conexiones(id);

    // tam_pagina = pedir_tam_bloque(id);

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
            
            manejar_ejecucion(path, qid, pc);
        }
        else if (cod_op == -1)
        {
            log_error(logger, "## Se desconectó Master... Terminando.");
            exit(EXIT_FAILURE);
        }
    }

    return 0;
}

void iniciar_worker(char* config_file)
{
    config = config_create(config_file);

    if (!config)
    {
        perror("config_create");
        exit(EXIT_FAILURE);
    }

    config_worker.ip_master = strdup(config_get_string_value(config, "IP_MASTER"));
    config_worker.puerto_master = strdup(config_get_string_value(config, "PUERTO_MASTER"));
    config_worker.ip_storage = strdup(config_get_string_value(config, "IP_STORAGE"));
    config_worker.puerto_storage = strdup(config_get_string_value(config, "PUERTO_STORAGE"));
    config_worker.tam_memoria = config_get_int_value(config, "TAM_MEMORIA");
    config_worker.retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
    config_worker.algoritmo_reemplazo = strdup(config_get_string_value(config, "ALGORITMO_REEMPLAZO"));
    config_worker.path_scripts = strdup(config_get_string_value(config, "PATH_SCRIPTS"));
    config_worker.level = log_level_from_string(config_get_string_value(config, "LOG_LEVEL"));

    logger = log_create("worker.log", "Worker", true, config_worker.level);

    if (!logger)
    {
        perror("log_create");
        exit(EXIT_FAILURE);
    }
    
    log_info(logger, "IP Master: %s", config_worker.ip_master);
    log_info(logger, "Puerto Master: %s", config_worker.puerto_master);
    log_info(logger, "IP Storage: %s", config_worker.ip_storage);
    log_info(logger, "Puerto Master: %s", config_worker.puerto_storage);
    log_info(logger, "Tamaño memoria: %d", config_worker.tam_memoria);
    log_info(logger, "Retardo memoria: %d", config_worker.retardo_memoria);
    log_info(logger, "Algoritmo reemplazo: %s", config_worker.algoritmo_reemplazo);
    log_info(logger, "Path scripts: %s", config_worker.path_scripts);
    log_info(logger, "Log Level: %d", config_worker.level);

    config_destroy(config);
}

void iniciar_conexiones(uint32_t id)
{
    socket_storage = crear_conexion(config_worker.ip_storage, config_worker.puerto_storage);

    if (socket_storage == -1 && false)
    {
        log_error(logger, "No se pudo establecer la conexión con Storage... Terminando.");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "## Conexion con Storage establecida correctamente!");

    socket_master_escucha = crear_conexion(config_worker.ip_master, config_worker.puerto_master);

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = HANDSHAKE_MASTER_WORKER_ESCUCHA;
    agregar_a_paquete(paquete, &id, sizeof(uint32_t));

    int res = enviar_paquete(paquete, socket_master_escucha);
    eliminar_paquete(paquete);

    if (socket_master_escucha == -1 || res < 0)
    {
        log_error(logger, "No se pudo establecer la conexión con Master para escucha... Terminando.");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "## Conexion con Master via escucha establecida correctamente!");

    socket_master_interrupt = crear_conexion(config_worker.ip_master, config_worker.puerto_master);

    paquete = crear_paquete();
    paquete->codigo_operacion = HANDSHAKE_MASTER_WORKER_INTERRUPT;
    agregar_a_paquete(paquete, &id, sizeof(uint32_t));

    res = enviar_paquete(paquete, socket_master_interrupt);
    eliminar_paquete(paquete);

    if (socket_master_interrupt == -1 || res < 0)
    {
        log_error(logger,"No se pudo establecer la conexión con Master para interrupt... Terminando.");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "## Conexion con Master via interrupt establecida correctamente!");
}

uint32_t pedir_tam_bloque(uint32_t id)
{
    uint32_t tam_bloque;

    t_paquete* paquete = crear_paquete();
    paquete->codigo_operacion = PEDIR_TAM_BLOQUE;
    agregar_a_paquete(paquete, &id, sizeof(uint32_t));

    enviar_paquete(paquete, socket_master_escucha);
    eliminar_paquete(paquete);

    int cod_op = recibir_operacion(socket_storage);

    if (cod_op != RECIBIR_TAM_BLOQUE)
    {
        log_error(logger, "No se recibio el tamaño de bloque... Terminando.");
        exit(EXIT_FAILURE);
    }

    t_list* storage_info = recibir_paquete(socket_master_escucha);

    tam_bloque = *(uint32_t*)list_get(storage_info, 0); //preguntar

    list_destroy_and_destroy_elements(storage_info, free);
    
    return tam_bloque;
}
