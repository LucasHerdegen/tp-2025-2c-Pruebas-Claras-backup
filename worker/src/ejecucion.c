#include "ejecucion.h"

void manejar_ejecucion(char* path, uint32_t qid, uint32_t pc)
{
    while (hay_que_ejecutar)
    {
        // char* instruccion_cadena = fetchear_proxima_instruccion(path, pc);

        // Instruccion instruccion = decode(instruccion_cadena);

        // execute(instruccion);

        if (hay_interrupcion)
        {
            
        }
    }

}