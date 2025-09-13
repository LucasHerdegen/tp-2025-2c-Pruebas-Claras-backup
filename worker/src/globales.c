#include "globales.h"

t_log* logger;
t_config* config;
ConfigWorker config_worker;
int socket_master_escucha;
int socket_master_interrupt;
int socket_storage;
bool hay_que_ejecutar = false;
bool hay_interrupcion = false;
uint32_t tam_pagina;

char* format_path(char *path, char *file_name)
{
    if (!path || !file_name)
        return NULL;

    size_t len = strlen(path) + strlen(file_name) + 1;
    char *code_path = malloc(len);

    if (!code_path)
        return NULL;

    strcpy(code_path, path);
    strcat(code_path, file_name);

    return code_path;
}