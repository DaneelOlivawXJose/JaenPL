#pragma once
#ifndef LEXER_H
#define LEXER_H

#include <string.h>
#include <ctype.h>
#include <stdlib.h>

/*
    KEYWORDS:
        u64, f16, etc
        return
        void

    IDENTIFIERS: variables nombres
*/

typedef enum {
    IDENTIFIER,
    CONSTANT,
    KEYWORD,
    OPEN_PARENTHESIS,
    CLOSE_PARENTHESIS,
    OPEN_BRACE,
    CLOSE_BRACE
} TokenKind;

typedef struct {
    TokenKind   tipo;
    const char *inicio;    // apunta DENTRO del buffer
    int         longitud;
    int         linea;
} Token;



typedef struct {
    const char* inicio;
    const char* actual;
    int linea;
} Lexer;

int lexer_main(char* archivo_jaen_text);

#endif