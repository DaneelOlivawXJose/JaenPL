#pragma once
#ifndef LEXER_H
#define LEXER_H

#include <stdbool.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

// Para meter un token nuevo, basta con anadirlo aqui
#define LISTA_TOKENS(X) \
    X(TOK_IDENTIFIER) \
    \
    X(TOK_IF) \
    X(TOK_ELSE) \
    X(TOK_ELSIF) \
    X(TOK_WHILE) \
    X(TOK_FOR) \
    X(TOK_FROM) \
    X(TOK_TO) \
    X(TOK_END) \
    X(TOK_RET) \
    X(TOK_VOID) \
    X(TOK_BREAK) \
    X(TOK_CONTINUE) \
    X(TOK_TRUE) \
    X(TOK_FALSE) \
    X(TOK_INF) \
    \
    X(TOK_U1) \
    X(TOK_U2) \
    X(TOK_U4) \
    X(TOK_U8) \
    X(TOK_U16) \
    X(TOK_U32) \
    X(TOK_U64) \
    X(TOK_I2) \
    X(TOK_I4) \
    X(TOK_I8) \
    X(TOK_I16) \
    X(TOK_I32) \
    X(TOK_I64) \
    X(TOK_F16) \
    X(TOK_F32) \
    X(TOK_F64) \
    X(TOK_BOOL) \
    X(TOK_CHAR) \
    X(TOK_STR) \
    \
    X(TOK_INT_LITERAL) \
    X(TOK_HEX_LITERAL) \
    X(TOK_BIN_LITERAL) \
    X(TOK_DECIMAL_LITERAL) \
    X(TOK_CHAR_LITERAL) \
    X(TOK_STR_LITERAL) \
    \
    X(TOK_OPEN_PARENTHESIS) \
    X(TOK_CLOSE_PARENTHESIS) \
    X(TOK_OPEN_CORCHETE) \
    X(TOK_CLOSE_CORCHETE) \
    X(TOK_OPEN_LLAVE) \
    X(TOK_CLOSE_LLAVE) \
    X(TOK_PUNTO) \
    X(TOK_PUNTO_COMA) \
    X(TOK_COMA) \
    X(TOK_DOS_PUNTOS) \
    X(TOK_DOS_PUNTOS_IGUAL) \
    \
    X(TOK_MAS) \
    X(TOK_MAS_MAS) \
    X(TOK_MAS_IGUAL) \
    X(TOK_MENOS) \
    X(TOK_MENOS_MENOS) \
    X(TOK_MENOS_IGUAL) \
    X(TOK_POR) \
    X(TOK_POR_IGUAL) \
    X(TOK_ELEVADO) \
    X(TOK_ENTRE) \
    X(TOK_ENTRE_IGUAL) \
    X(TOK_RESTO) \
    \
    X(TOK_IGUAL) \
    X(TOK_IGUAL_IGUAL) \
    X(TOK_NOT) \
    X(TOK_EXCLAMACION_IGUAL) \
    X(TOK_MENOR) \
    X(TOK_MENOR_IGUAL) \
    X(TOK_MAYOR) \
    X(TOK_MAYOR_IGUAL) \
    \
    X(TOK_AND_AND) \
    X(TOK_OR_OR) \
    \
    X(TOK_AND) \
    X(TOK_OR) \
    X(TOK_XOR) \
    X(TOK_NOT_BITS) \
    X(TOK_SHL) \
    X(TOK_SHR) \
    \
    X(TOK_IMPORT) \
    X(TOK_EXPORT) \
    X(TOK_CONST) \
    X(TOK_STRUCT) \
    X(TOK_NEWLINE) \
    X(TOK_EOF) \
    X(TOK_ERROR)

#define COMO_ENUM(nombre) nombre,
typedef enum {
    LISTA_TOKENS(COMO_ENUM)
} TipoToken;
#undef COMO_ENUM

const char *nombre_token(TipoToken tipo);

typedef struct {
    const char *texto;
    TipoToken tipo;
} PalabraReservada;

static const PalabraReservada reservadas[] = {
    { "if",    TOK_IF },
    { "else",    TOK_ELSE },
    { "elsif",    TOK_ELSIF },
    { "while", TOK_WHILE },
    { "u1",    TOK_U1 },
    { "u2",    TOK_U2 },
    { "u4",    TOK_U4 },
    { "u8",    TOK_U8 },
    { "u16",    TOK_U16 },
    { "u32",    TOK_U32 },
    { "u64",    TOK_U64 },
    { "i2",    TOK_I2 },
    { "i4",    TOK_I4 },
    { "i8",    TOK_I8 },
    { "i16",    TOK_I16 },
    { "i32",    TOK_I32 },
    { "i64",    TOK_I64 },
    { "f16",    TOK_F16 },
    { "f32",    TOK_F32 },
    { "f64",    TOK_F64 },
    { "bool",    TOK_BOOL },
    { "char",    TOK_CHAR },
    { "str",    TOK_STR },
    { "void",    TOK_VOID },
    { "true",    TOK_TRUE },
    { "false",    TOK_FALSE },
    { "inf",    TOK_INF },
    { "continue",    TOK_CONTINUE },
    { "break",    TOK_BREAK },
    { "ret",   TOK_RET },
    { "for",   TOK_FOR },
    { "from",   TOK_FROM },
    { "to",   TOK_TO },
    { "import",   TOK_IMPORT },
    { "export",   TOK_EXPORT },
    { "const",   TOK_CONST },
    { "struct",   TOK_STRUCT },
    { "end",   TOK_END },
};

typedef struct {
    const char texto;
    TipoToken tipo;
} SimbolosReservados;

static const SimbolosReservados simbolos[] = {
    { '(',    TOK_OPEN_PARENTHESIS },
    { ')',    TOK_CLOSE_PARENTHESIS },
    { '[',    TOK_OPEN_CORCHETE },
    { ']',    TOK_CLOSE_CORCHETE },
    { '{',    TOK_OPEN_LLAVE },
    { '}',    TOK_CLOSE_LLAVE },
    { '.',    TOK_PUNTO },
    { ';',    TOK_PUNTO_COMA },
    { '\n',   TOK_NEWLINE },
    { '\0',   TOK_EOF },
    { ',',   TOK_COMA },
    { ':',   TOK_DOS_PUNTOS },
    { '+',   TOK_MAS },
    { '-',   TOK_MENOS },
    { '*',   TOK_POR },
    { '=',   TOK_IGUAL },
    { '/',   TOK_ENTRE },
    { '%',   TOK_RESTO },
    { '!',   TOK_NOT },
    { '&',   TOK_AND },
    { '|',   TOK_OR },
    { '^',   TOK_XOR },
    { '~',   TOK_NOT_BITS },
    { '<',   TOK_MENOR },
    { '>',   TOK_MAYOR },
};

#define N_RESERVADAS (sizeof(reservadas) / sizeof(reservadas[0]))
#define N_SIMBOLOS (sizeof(simbolos) / sizeof(simbolos[0]))

typedef struct {
    TipoToken   tipo;
    const char *inicio;    // apunta dentro de fuente
    int         longitud;
    int         linea;
} Token;

typedef struct {
    Token* tokens;      // NULL si falla
    size_t elementos;
    size_t capacidad;
    char*  fuente;
} ListaTokens;

typedef struct {
    const char* inicio;
    const char* actual;
    int linea;
} Lexer;

// fuente viene de malloc y pasa a ser de la lista
ListaTokens lexer_texto(char *fuente, int linea, bool imprimir);

ListaTokens lexer_main(char *texto_archivo, bool imprimir);

#endif