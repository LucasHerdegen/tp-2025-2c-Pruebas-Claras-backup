#include "estructuras_globales.h"

t_config* config;
t_log* logger;
t_config_master config_master;
_Atomic uint32_t qid_global = 0;

t_list* lista_new;
t_list* lista_ready;
t_list* lista_exec;
t_list* lista_exit;
t_list* lista_workers;

pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exec = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exit = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_workers = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_new = PTHREAD_MUTEX_INITIALIZER;

sem_t sem_cantidad_ready;
sem_t sem_cantidad_workers;

Query* buscar_query_por_qid(uint32_t qid, int* idx)
{
    Query* actual = NULL;

    pthread_mutex_lock(&mutex_ready);

    for (int i = 0; i < list_size(lista_ready); i++)
    {
        actual = list_get(lista_ready, i);

        if (actual && actual->qid == qid)
        {
            pthread_mutex_unlock(&mutex_ready);
            if (idx) *idx = i;
            return actual;
        }
    }
    pthread_mutex_unlock(&mutex_ready);

    pthread_mutex_lock(&mutex_exec);

    for (int i = 0; i < list_size(lista_exec); i++)
    {
        actual = list_get(lista_exec, i);

        if (actual && actual->qid == qid)
        {
            pthread_mutex_unlock(&mutex_exec);
            if (idx) *idx = i;
            return actual;
        }
    }

    pthread_mutex_unlock(&mutex_exec);

    pthread_mutex_lock(&mutex_exit);

    for (int i = 0; i < list_size(lista_exit); i++)
    {
        actual = list_get(lista_exit, i);

        if (actual && actual->qid == qid)
        {
            pthread_mutex_unlock(&mutex_exit);
            if (idx) *idx = i;
            return actual;
        }
    }

    pthread_mutex_unlock(&mutex_exit);

    return NULL;
}


Worker* buscar_worker_por_id(uint32_t id)
{
    Worker* actual = NULL;

    pthread_mutex_lock(&mutex_workers);

    for (int i = 0; i < list_size(lista_workers); i++)
    {
        actual = list_get(lista_workers, i);

        if (actual && actual->id == id)
        {
            pthread_mutex_unlock(&mutex_workers);
            return actual;
        }
    }

    pthread_mutex_unlock(&mutex_workers);

    return NULL;
}