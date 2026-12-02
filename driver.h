#pragma once
#ifndef DRIVER.H
#define DRIVER

typedef enum {
    U4,
    RETURN,
    VOID
} KEYWORD;

typedef enum {
    OPEN,
    CLOSE
} PARENTHESIS;

typedef enum {
    OPEN,
    CLOSE
} BRACE;

typedef enum {
    IDENTIFIER,
    CONSTANT,
    KEYWORD,
    PARENTHESIS,
    BRACE
} Token;

#endif