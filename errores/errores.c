#include "errores.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static const char *fichero = NULL;

void errores_fichero(const char *nombre)
{
    fichero = nombre;
}

const char *errores_fichero_actual(void)
{
    return fichero;
}

void error_prefijo(int linea)
{
    if (fichero == NULL)
        printf("ERROR linea %d: ", linea);
    else
        printf("ERROR linea %d de %s: ", linea, fichero);
}

_Noreturn void error_linea(int linea, const char *formato, ...)
{
    va_list args;
    va_start(args, formato);
    error_prefijo(linea);
    vprintf(formato, args);
    printf("\n");
    va_end(args);
    exit(1);
}
