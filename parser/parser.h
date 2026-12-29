#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../lexer/lexer.h"
#include "ast.h"

typedef struct {
    ListaTokens lista_tokens;

    size_t  pos;
} EstadoParser;

Nodo* parser_main(ListaTokens lista_tokens);

// Para el {x + 1} de un out
Nodo* parser_expresion(const char* texto, size_t longitud, int linea);

#endif