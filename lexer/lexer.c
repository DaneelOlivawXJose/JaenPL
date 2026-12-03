#include <stdio.h>
#include "driver.h"
#include "lexer.h"

// Funciones del analisis del lexer
static bool fin(Lexer* lx)
{
    return *lx->actual == '\0';
}

static char mirar(Lexer* lx)
{
    return *lx->actual;
}

static char mirar_siguiente(Lexer *lx)
{
    if (fin(lx)) return '\0';         // no leer más allá del final
    return lx->actual[1];             // una posición por delante, NO mueve
}

static char avanzar(Lexer *lx)
{
    char c = *lx->actual;             // 1) me guardo el carácter
    lx->actual++;                     // 2) muevo el dedo
    return c;                         // 3) devuelvo lo que había
}

static bool coincide(Lexer *lx, char esperado)
{
    if (mirar(lx) != esperado) return false;   // no es: no toco nada
    lx->actual++;                              // sí es: me lo como
    return true;
}

static Token crear_token(Lexer *lx, TokenKind tipo)
{
    Token t;
    t.tipo     = tipo;
    t.inicio   = lx->inicio;
    t.longitud = (int)(lx->actual - lx->inicio);   // resta de punteros
    t.linea    = lx->linea;
    return t;
}

char* leer_archivo_completo(const char* archivo_jaen_text)
{
    FILE *archivo_jaen = fopen(archivo_jaen_text, "rb");
    if (archivo_jaen == NULL)
    {
        printf("NO se puede abrir el archivo PERRRRROOOOOO");
        return NULL;
    }

    // Leo el archivo completo
    int c;
    size_t tam = 0;
    while((c = fgetc(archivo_jaen)) != EOF)
    {
        tam++;
    }
    // Para el \0
    tam++;
    rewind(archivo_jaen);

    char* buffer = malloc((tam+1) * sizeof(char));
    fread(buffer, sizeof(char), tam, archivo_jaen);
    buffer[tam] = '\0';

    fclose(archivo_jaen);
    return buffer;
}

void lexer_init(Lexer *lx, const char *fuente)
{
    lx->actual = fuente;
    lx->inicio = fuente;
    lx->linea = 1;
}

Token siguiente_token()
{
    // Primero salto espacios y caracteres sobrantes


    // Arbol de decision
}

int lexer_main(char* archivo_jaen_text)
{
    // Guardo en buffer el contenido de .jaen
    char* buffer = leer_archivo_completo(archivo_jaen_text);

    // Inicializo el lexer
    Lexer lx;
    lexer_init(&lx, buffer);

    // Array de tokens para el parsing tree
    Token tok;
    do {
        // Leo token
        tok = siguiente_token(&lx);

        // Printeo de momento, habria que hacer realloc y guardar en un array
        printf("%3d  %-14s  \"%.*s\"\n", t.linea, nombre_token(t.tipo), t.longitud, t.inicio);
    } while (tok.tipo != TOK_EOF && tok.tipo != TOK_ERROR);
    

    free(buffer);
    return 0;
}