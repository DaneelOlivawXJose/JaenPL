#ifndef ERRORES_H
#define ERRORES_H

// NULL: el fichero principal
void errores_fichero(const char *nombre);
const char *errores_fichero_actual(void);

_Noreturn void error_linea(int linea, const char *formato, ...);

void error_prefijo(int linea);

#endif
