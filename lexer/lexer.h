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
    TOK_IDENTIFIER,
    CONSTANT,
    TOK_IF,
    TOK_NEWLINE,
    TOK_WHILE,
    TOK_U4,
    TOK_U8,
    TOK_OPEN_PARENTHESIS,
    TOK_CLOSE_PARENTHESIS,
    TOK_OPEN_BRACE,
    TOK_CLOSE_BRACE,
    TOK_EOF,
    TOK_ERROR,
    TOK_RET,
    TOK_HEX,
    TOK_BIN,
    TOK_INT,
    TOK_DECIMAL,
    TOK_DEBUG
} TokenKind;

typedef struct { 
    const char *texto;
    TokenKind tipo;
} PalabraReservada;

static const PalabraReservada reservadas[] = {
    { "if",    TOK_IF },
    { "while", TOK_WHILE },
    { "u4",    TOK_U4 },
    { "u8",    TOK_U8 },
    { "ret",   TOK_RET },
};

typedef struct { 
    const char texto;
    TokenKind tipo;
} SimbolosReservados;

static const SimbolosReservados simbolos[] = {
    { '{',    TOK_OPEN_BRACE },
    { '}',    TOK_CLOSE_BRACE },
    { '(',    TOK_OPEN_PARENTHESIS },
    { ')',    TOK_CLOSE_PARENTHESIS },
    { '\n',   TOK_NEWLINE },
    { '\0',   TOK_EOF }
};

#define N_RESERVADAS (sizeof(reservadas) / sizeof(reservadas[0]))
#define N_SIMBOLOS (sizeof(simbolos) / sizeof(simbolos[0]))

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