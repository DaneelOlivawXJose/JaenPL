#ifndef MODULOS_H
#define MODULOS_H

#include "../parser/ast.h"

typedef struct Modulo {
    char *ruta;
    char *nombre;               // como sale en el import, NULL en el principal
    Nodo *programa;
    int   numero;
    bool  cargando;

    struct Modulo **imports;
    size_t          cantidad_imports;
} Modulo;

typedef struct {
    Modulo **elementos;         // el principal es el ultimo
    size_t   cantidad;
} Modulos;

Modulos modulos_cargar(const char *ruta, Nodo *programa);
void modulos_liberar(Modulos *modulos);

#endif
