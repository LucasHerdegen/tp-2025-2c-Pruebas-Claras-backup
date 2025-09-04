#include "estructuras_globales.h"

t_config* config;
t_log* logger;
t_config_master config_master;
uint32_t qid_global = 0;

t_list* lista_ready;
t_list* lista_exec;
t_list* lista_exit;
t_list* lista_workers;

pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exec = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exit = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_workers = PTHREAD_MUTEX_INITIALIZER;

sem_t grado_multiprogramacion;

bool esta_conectado(int socket_fd)
{
    return send(socket_fd, NULL, 0, MSG_NOSIGNAL) != -1;
}