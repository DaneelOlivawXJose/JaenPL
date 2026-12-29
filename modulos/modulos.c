#define _DEFAULT_SOURCE         // para realpath

#include "modulos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../errores/errores.h"
#include "../lexer/lexer.h"
#include "../parser/parser.h"

static void *crecer(void *bloque, size_t bytes)
{
    void *nuevo = realloc(bloque, bytes);
    if (nuevo == NULL)
    {
        fprintf(stderr, "No queda memoria cargando los import\n");
        exit(EXIT_FAILURE);
    }
    return nuevo;
}

static Modulo *nuevo_modulo(char *ruta, char *nombre, Nodo *programa, int numero)
{
    Modulo *m = crecer(NULL, sizeof *m);
    *m = (Modulo){ .ruta = ruta, .nombre = nombre, .programa = programa, .numero = numero, .cargando = true };
    return m;
}

typedef struct {
    Modulo **elementos;
    size_t   cantidad;
} Abiertos;

// La ruta es relativa al fichero que importa
static char *ruta_import(const char *desde, const char *escrita, int linea)
{
    if (strchr(escrita, '\\') != NULL)
        error_linea(linea, "en la ruta de un import, separa las carpetas con /");

    size_t largo = strlen(escrita);
    const char *extension = largo > 5 && strcmp(escrita + largo - 5, ".jaen") == 0 ? "" : ".jaen";

    const char *barra = strrchr(desde, '/');
    int carpeta = barra == NULL || escrita[0] == '/' ? 0 : (int)(barra - desde) + 1;

    size_t bytes = (size_t)carpeta + largo + strlen(extension) + 1;
    char *ruta = crecer(NULL, bytes);
    snprintf(ruta, bytes, "%.*s%s%s", carpeta, desde, escrita, extension);
    return ruta;
}

static void cargar_imports(Modulos *modulos, Abiertos *abiertos, Modulo *m);

static Modulo *cargar(Modulos *modulos, Abiertos *abiertos, const Modulo *desde, const Nodo *import)
{
    char *ruta = ruta_import(desde->ruta, import->import.ruta, import->linea);
    char *completa = realpath(ruta, NULL);
    free(ruta);
    if (completa == NULL)
        error_linea(import->linea, "no se encuentra el fichero del import \"%s\"", import->import.ruta);

    for (size_t i = 0; i < abiertos->cantidad; i++)
    {
        Modulo *otro = abiertos->elementos[i];
        if (strcmp(otro->ruta, completa) != 0)
            continue;
        if (otro->cargando)
            error_linea(import->linea, "import circular: \"%s\" ya esta importando a este fichero", import->import.ruta);
        free(completa);
        return otro;
    }

    // Los errores ya son de este fichero
    const char *anterior = errores_fichero_actual();
    Modulo *m = nuevo_modulo(completa, ast_copiar_texto(import->import.ruta, strlen(import->import.ruta)),
                             NULL, (int)abiertos->cantidad);
    abiertos->elementos = crecer(abiertos->elementos, (abiertos->cantidad + 1) * sizeof *abiertos->elementos);
    abiertos->elementos[abiertos->cantidad++] = m;
    errores_fichero(m->nombre);

    ListaTokens tokens = lexer_main(m->ruta, false);
    if (tokens.tokens == NULL)
        exit(3);
    m->programa = parser_main(tokens);
    free(tokens.tokens);
    free(tokens.fuente);
    cargar_imports(modulos, abiertos, m);

    errores_fichero(anterior);
    return m;
}

static void cargar_imports(Modulos *modulos, Abiertos *abiertos, Modulo *m)
{
    const ListaNodos *imports = &m->programa->programa.imports;
    m->imports = crecer(NULL, (imports->cantidad + 1) * sizeof *m->imports);

    for (size_t i = 0; i < imports->cantidad; i++)
    {
        const Nodo *import = imports->elementos[i];
        Modulo *otro = cargar(modulos, abiertos, m, import);
        if (otro->programa->programa.exports.cantidad == 0)
            error_linea(import->linea, "\"%s\" no exporta nada: le falta un export al final", import->import.ruta);

        bool repetido = false;
        for (size_t j = 0; j < m->cantidad_imports; j++)
            repetido = repetido || m->imports[j] == otro;
        if (!repetido)
            m->imports[m->cantidad_imports++] = otro;
    }

    m->cargando = false;
    modulos->elementos = crecer(modulos->elementos, (modulos->cantidad + 1) * sizeof *modulos->elementos);
    modulos->elementos[modulos->cantidad++] = m;
}

Modulos modulos_cargar(const char *ruta, Nodo *programa)
{
    Modulos modulos = {0};
    Abiertos abiertos = {0};

    char *completa = realpath(ruta, NULL);
    if (completa == NULL)
        completa = ast_copiar_texto(ruta, strlen(ruta));
    Modulo *principal = nuevo_modulo(completa, NULL, programa, 0);
    abiertos.elementos = crecer(NULL, sizeof *abiertos.elementos);
    abiertos.elementos[abiertos.cantidad++] = principal;

    cargar_imports(&modulos, &abiertos, principal);
    free(abiertos.elementos);
    return modulos;
}

void modulos_liberar(Modulos *modulos)
{
    for (size_t i = 0; i < modulos->cantidad; i++)
    {
        Modulo *m = modulos->elementos[i];
        ast_liberar(m->programa);
        free(m->ruta);
        free(m->nombre);
        free(m->imports);
        free(m);
    }
    free(modulos->elementos);
    *modulos = (Modulos){0};
}
