#include "tipos.h"

#include <stdio.h>
#include <string.h>

const TipoDato SIN_TIPO = {0};

TipoDato tipo_simple(Tipo base)      { return (TipoDato){ .base = base }; }
bool es_array(TipoDato tipo)         { return tipo.forma.cantidad > 0; }
bool es_struct(TipoDato tipo)        { return tipo.base == TIPO_STRUCT && !es_array(tipo); }
bool es_entero(TipoDato tipo)        { return tipo.base >= TIPO_U1 && tipo.base <= TIPO_I64 && !es_array(tipo); }
bool es_decimal(TipoDato tipo)       { return tipo.base >= TIPO_F16 && tipo.base <= TIPO_F64 && !es_array(tipo); }

bool mismo_tipo(TipoDato a, TipoDato b)
{
    if (a.base != b.base || a.definicion != b.definicion ||
        a.forma.cantidad != b.forma.cantidad || a.forma.abierta != b.forma.abierta)
        return false;
    for (size_t i = 0; i < a.forma.cantidad; i++)
        if (a.forma.tamano[i] != b.forma.tamano[i])
            return false;
    return true;
}

TipoDato tipo_elemento(TipoDato array)
{
    array.forma = (Forma){0};
    return array;
}

TipoDato tipo_fila(TipoDato array)
{
    TipoDato fila = tipo_elemento(array);
    fila.forma.cantidad = array.forma.cantidad - 1;
    for (size_t i = 0; i < fila.forma.cantidad; i++)
        fila.forma.tamano[i] = array.forma.tamano[i + 1];
    return fila;
}

size_t total_elementos(const Forma *forma)
{
    size_t total = 1;
    for (size_t i = 0; i < forma->cantidad; i++)
        total *= forma->tamano[i];
    return total;
}

TextoTipo texto_tipo(TipoDato tipo)
{
    TextoTipo t;
    size_t usado;
    if (tipo.base == TIPO_STRUCT)
        usado = (size_t)snprintf(t.texto, sizeof t.texto, "struct %.80s", tipo.nombre);
    else
        usado = (size_t)snprintf(t.texto, sizeof t.texto, "%s", nombre_tipo(tipo.base));

    if (tipo.forma.abierta)
    {
        snprintf(t.texto + usado, sizeof t.texto - usado, "[%.*s]", (int)tipo.forma.cantidad - 1, ",,,,,,,,");
        return t;
    }
    for (size_t i = 0; i < tipo.forma.cantidad; i++)
        usado += (size_t)snprintf(t.texto + usado, sizeof t.texto - usado, "%s%zu%s", i == 0 ? "[" : ", ",
                                  tipo.forma.tamano[i], i + 1 == tipo.forma.cantidad ? "]" : "");
    return t;
}

Tipo tipo_casteo(const char *funcion)
{
    if (strncmp(funcion, "a_", 2) != 0)
        return TIPO_NINGUNO;
    for (Tipo t = TIPO_U1; t <= TIPO_CHAR; t++)
        if (strcmp(funcion + 2, nombre_tipo(t)) == 0)
            return t;
    return TIPO_NINGUNO;
}

const Nodo *raiz_lugar(const Nodo *n)
{
    while (n->clase == NODO_INDICE || n->clase == NODO_CAMPO)
        n = n->clase == NODO_INDICE ? n->indice.array : n->campo.objeto;
    return n;
}

bool es_lugar(const Nodo *n)
{
    return raiz_lugar(n)->clase == NODO_VARIABLE;
}
