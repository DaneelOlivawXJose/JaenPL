#ifndef GENERADOR_H
#define GENERADOR_H

/* Pasa el arbol a C. v_ variables, f_ funciones, s_ structs, c_ campos.
   Lo de los imports lleva su numero: f1_, v2_ */

#include <stdio.h>
#include "../modulos/modulos.h"

void generador_main(const Modulos *modulos, FILE *salida);

#endif
