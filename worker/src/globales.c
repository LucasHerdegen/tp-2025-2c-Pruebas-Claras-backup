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