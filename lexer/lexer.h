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
    TokenKind tokenKind;

    // If its keyword or identifier 
    char* value;
} Token;

int lexer_main(char* archivo_jaen_text);

#endif