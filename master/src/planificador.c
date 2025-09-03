#include "planificador.h"

void iniciar_planificador()
{
    pthread_t hilo_planificador;
    int res;

    if (strcmp(config_master.algoritmo_planificacion, "FIFO") == 0)
        res = pthread_create(&hilo_planificador, NULL, planificador_fifo, NULL);
    
    else if (strcmp(config_master.algoritmo_planificacion, "PRIORIDADES") == 0)
        res = pthread_create(&hilo_planificador, NULL, planificador_prioridades, NULL);
    
    else
    {
        log_error(logger, "Algoritmo de planificación no reconocido.");
        exit(EXIT_FAILURE);
    }

    if (res != 0)
    {
        log_error(logger, "Se produjo un error al iniciar el planificador.");
        exit(EXIT_FAILURE);
    }

    pthread_detach(hilo_planificador);

    log_info(logger, "Planificador iniciado correctamente con algoritmo: %s",
        config_master.algoritmo_planificacion);
}

void* planificador_fifo()
{
    return NULL;
}

void* planificador_prioridades()
{
    return NULL;
}