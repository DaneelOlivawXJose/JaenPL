#include <stdio.h>
#include <stdbool.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

#include "../errores/errores.h"
#include "driver.h"
#include "lexer.h"

#define DEPURAR(...) fprintf(stderr, __VA_ARGS__)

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
    if (fin(lx)) return '\0';
    return lx->actual[1];             // no avanza
}

static char mirar_n(Lexer *lx, int n)
{
    if (fin(lx)) return '\0';
    return lx->actual[n];
}

static char avanzar(Lexer *lx)
{
    char c = *lx->actual;
    lx->actual++;
    return c;
}

static Token crear_token(Lexer *lx, TipoToken tipo)
{
    Token t;
    t.tipo     = tipo;
    t.inicio   = lx->inicio;
    t.longitud = (int)(lx->actual - lx->inicio);
    t.linea    = lx->linea;
    return t;
}

char* leer_archivo_completo(const char* texto_archivo)
{
    FILE *archivo_jaen = fopen(texto_archivo, "rb");
    if (archivo_jaen == NULL)
    {
        DEPURAR("NO se puede abrir el archivo PERRRRROOOOOO");
        return NULL;
    }

    int c;
    size_t tam = 0;
    while((c = fgetc(archivo_jaen)) != EOF)
    {
        tam++;
    }
    rewind(archivo_jaen);

    char* buffer = malloc((tam+1) * sizeof(char));
    size_t leidos = fread(buffer, sizeof(char), tam, archivo_jaen);
    buffer[leidos] = '\0';

    fclose(archivo_jaen);
    return buffer;
}

void iniciar_lexer(Lexer *lx, const char *fuente)
{
    lx->actual = fuente;
    lx->inicio = fuente;
    lx->linea = 1;
}

bool lexema_es(Lexer* lx, const char* palabra)
{
    size_t longitud = lx->actual - lx->inicio;
    size_t long_palabra = strlen(palabra);
    return(longitud == long_palabra && memcmp(lx->inicio, palabra, longitud) == 0);
}

// // y /* */ como en C, HH y HH88 88HH la hora
void analizar_comentarios(Lexer* lx, int* flag)
{
    if(mirar(lx) == '/' && mirar_siguiente(lx) == '/')
    {
        while(mirar(lx) != '\n' && mirar(lx) != '\0')
        {
            avanzar(lx);
        }
        *flag = 1;
        return;
    }

    if(mirar(lx) == '/' && mirar_siguiente(lx) == '*')
    {
        avanzar(lx);
        avanzar(lx);
        while(!(mirar(lx) == '*' && mirar_siguiente(lx) == '/'))
        {
            if (mirar(lx) == '\0')
            {
                *flag = 0;
                return;
            }

            if (mirar(lx) == '\n')
            {
                lx->linea++;
            }

            avanzar(lx);
        }
        avanzar(lx);
        avanzar(lx);
        *flag = 1;
        return;
    }

    if(mirar(lx) == 'H' && mirar_siguiente(lx) == 'H' && mirar_n(lx, 2) != '8')
    {
        *flag = 1;
        while(mirar(lx) != '\n' && mirar(lx) != '\0')
        {
            avanzar(lx);
        }
    }

    if(mirar(lx) == 'H' && mirar_siguiente(lx) == 'H' && mirar_n(lx, 2) == '8' && mirar_n(lx, 3) == '8')
    {
        while(!(mirar(lx) == '8' && mirar_siguiente(lx) == '8' && mirar_n(lx, 2) == 'H' && mirar_n(lx, 3) == 'H'))
        {
            if (mirar_siguiente(lx) == '\0')
            {
                *flag = 0;
                return;
            }

            if(mirar(lx) == '\n')
            {
                lx->linea++;
            }

            avanzar(lx);
        }
        avanzar(lx);
        avanzar(lx);
        avanzar(lx);
        avanzar(lx);
        *flag = 1;
    }

    if (*flag != 1)
    {
        *flag = 2;
    }
}

Token analizar_simbolos(Lexer* lx, int* flag)
{
    Token ret_tok;
    char c = mirar(lx);

    for (unsigned int i = 0; i < N_SIMBOLOS; i++)
    {
        if(simbolos[i].texto == c || c == '"' || c == '\'')
        {
            avanzar(lx);
            if (c == '+')
            {
                if (mirar(lx) == '=')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_MAS_IGUAL);
                } else if (mirar(lx) == '+') {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_MAS_MAS);
                } else {
                    ret_tok = crear_token(lx, TOK_MAS);
                }
            } else if (c == '-') {
                if (mirar(lx) == '=')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_MENOS_IGUAL);
                } else if (mirar(lx) == '-') {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_MENOS_MENOS);
                } else {
                    ret_tok = crear_token(lx, TOK_MENOS);
                }
            } else if (c == '*') {
                if (mirar(lx) == '=')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_POR_IGUAL);
                } else if (mirar(lx) == '*') {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_ELEVADO);
                } else {
                    ret_tok = crear_token(lx, TOK_POR);
                }
            } else if (c == ':') {
                if (mirar(lx) == '=')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_DOS_PUNTOS_IGUAL);
                } else {
                    ret_tok = crear_token(lx, TOK_DOS_PUNTOS);
                }
            } else if (c == '=') {
                if (mirar(lx) == '=')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_IGUAL_IGUAL);
                } else {
                    ret_tok = crear_token(lx, TOK_IGUAL);
                }
            } else if (c == '/') {
                if (mirar(lx) == '=')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_ENTRE_IGUAL);
                } else {
                    ret_tok = crear_token(lx, TOK_ENTRE);
                }
            } else if (c == '!') {
                if (mirar(lx) == '=')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_EXCLAMACION_IGUAL);
                } else {
                    ret_tok = crear_token(lx, TOK_NOT);
                }
            } else if (c == '&') {
                if (mirar(lx) == '&')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_AND_AND);
                } else {
                    ret_tok = crear_token(lx, TOK_AND);
                }
            } else if (c == '|') {
                if (mirar(lx) == '|')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_OR_OR);
                } else {
                    ret_tok = crear_token(lx, TOK_OR);
                }
            } else if (c == '<') {
                if (mirar(lx) == '=')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_MENOR_IGUAL);
                } else if (mirar(lx) == '<') {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_SHL);
                } else {
                    ret_tok = crear_token(lx, TOK_MENOR);
                }
            } else if (c == '>') {
                if (mirar(lx) == '=')
                {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_MAYOR_IGUAL);
                } else if (mirar(lx) == '>') {
                    avanzar(lx);
                    ret_tok = crear_token(lx, TOK_SHR);
                } else {
                    ret_tok = crear_token(lx, TOK_MAYOR);
                }
            } else if (c == '"') {
                while (mirar(lx) != '"')
                {
                    if (mirar(lx) == '\0' || mirar(lx) == '\n')
                    {
                        DEPURAR("str mal declarado\n");
                        lx->actual = lx->inicio + 1;
                        ret_tok = crear_token(lx, TOK_ERROR);
                        *flag = 1;
                        return ret_tok;
                    }

                    if (mirar(lx) == '\\')
                    {
                        avanzar(lx);
                        if (mirar(lx) == '\0' || mirar(lx) == '\n')
                        {
                            *flag = 1;
                            DEPURAR("...");
                            lx->actual = lx->inicio + 1;
                            return crear_token(lx, TOK_ERROR);
                        }
                        avanzar(lx);
                        continue;
                    }
                    avanzar(lx);
                }
                avanzar(lx);
                ret_tok = crear_token(lx, TOK_STR_LITERAL);
            } else if (c == '\'') {
                while (mirar(lx) != '\'')
                {
                    if (mirar(lx) == '\0' || mirar(lx) == '\n')
                    {
                        DEPURAR("char mal declarado\n");
                        lx->actual = lx->inicio + 1;
                        ret_tok = crear_token(lx, TOK_ERROR);
                        *flag = 1;
                        return ret_tok;
                    }

                    if (mirar(lx) == '\\')
                    {
                        avanzar(lx);
                        if (mirar(lx) == '\0' || mirar(lx) == '\n')
                        {
                            *flag = 1;
                            DEPURAR("...");
                            lx->actual = lx->inicio + 1;
                            return crear_token(lx, TOK_ERROR);
                        }
                        avanzar(lx);
                        continue;
                    }
                    avanzar(lx);
                }
                avanzar(lx);
                ret_tok = crear_token(lx, TOK_CHAR_LITERAL);
            }else {
                ret_tok = crear_token(lx, simbolos[i].tipo);
            }

            *flag = 1;

            if (c == '\n')
                lx->linea++;
            return ret_tok;
        }
    }
    *flag = 0;
}

static bool es_digito_base(char c, int base)
{
    unsigned char u = (unsigned char)c;
    if (c == '_')    return true;
    if (base == 2)   return c == '0' || c == '1';
    if (base == 16)  return isxdigit(u);
    return isdigit(u);
}

static Token leer_numero(Lexer *lx)
{
    TipoToken tipo = TOK_INT_LITERAL;

    if (mirar(lx) == '0' && (mirar_siguiente(lx) == 'x' || mirar_siguiente(lx) == 'b'))
    {
        int base = (mirar_siguiente(lx) == 'x') ? 16 : 2;
        tipo     = (base == 16) ? TOK_HEX_LITERAL : TOK_BIN_LITERAL;
        avanzar(lx);
        avanzar(lx);

        bool hay_digitos = false;
        while (es_digito_base(mirar(lx), base))
        {
            if (mirar(lx) != '_')
                hay_digitos = true;
            avanzar(lx);
        }

        if (!hay_digitos)
        {
            lx->actual = lx->inicio + 2;
            DEPURAR("Linea %d: '%.2s' sin digitos detras\n", lx->linea, lx->inicio);
            return crear_token(lx, TOK_ERROR);
        }
    }
    else
    {
        while (es_digito_base(mirar(lx), 10))
            avanzar(lx);

        // "1." no es un decimal
        if (mirar(lx) == '.' && isdigit((unsigned char)mirar_siguiente(lx)))
        {
            tipo = TOK_DECIMAL_LITERAL;
            avanzar(lx);
            while (isdigit((unsigned char)mirar(lx)))
                avanzar(lx);
        }
    }

    // 0b102, 0xFG, 12abc
    if (isalnum((unsigned char)mirar(lx)) || mirar(lx) == '_')
    {
        while (isalnum((unsigned char)mirar(lx)) || mirar(lx) == '_')
            avanzar(lx);
        DEPURAR("Linea %d: numero mal escrito '%.*s'\n",
                lx->linea, (int)(lx->actual - lx->inicio), lx->inicio);
        return crear_token(lx, TOK_ERROR);
    }

    return crear_token(lx, tipo);
}

Token siguiente_token(Lexer* lx)
{
    Token ret_tok;

    while(true)
    {
        if(mirar(lx) == ' ' || mirar(lx) == '\t' || mirar(lx) == '\r')
        {
            avanzar(lx);
            continue;
        }

        const char *apertura = lx->actual;
        int linea_apertura = lx->linea;
        int flag_comentarios = 2;
        analizar_comentarios(lx, &flag_comentarios);
        if (flag_comentarios == 0)
        {
            DEPURAR("Te has dejado un comentario sin cerrar\n");
            lx->inicio = apertura;
            lx->actual = apertura + (*apertura == '/' ? 2 : 4);
            lx->linea  = linea_apertura;
            ret_tok = crear_token(lx, TOK_ERROR);
            return ret_tok;
        } else if (flag_comentarios == 1) {
            continue;
        } else {
            break;
        }
    }

    lx->inicio = lx->actual;
    char c = mirar(lx);
    if (c == '\0')
    {
        ret_tok = crear_token(lx, TOK_EOF);
        return ret_tok;
    }

    if(isalpha(c) || c == '_')
    {
        while(isalpha(mirar(lx)) || isdigit(mirar(lx)) || mirar(lx) == '_')
        {
            avanzar(lx);
        }

        for (unsigned int i = 0; i < N_RESERVADAS; i++)
        {
            if (lexema_es(lx, reservadas[i].texto))
            {
                ret_tok = crear_token(lx, reservadas[i].tipo);
                return ret_tok;
            }
        }

        ret_tok = crear_token(lx, TOK_IDENTIFIER);
        return ret_tok;
    }

    int flag_tok = 3;

    if (isdigit((unsigned char)c))
        return leer_numero(lx);

    int flag_simbolos = 0;
    ret_tok = analizar_simbolos(lx, &flag_simbolos);

    if(flag_simbolos == 0)
    {
        avanzar(lx);
        ret_tok = crear_token(lx, TOK_ERROR);
        DEPURAR("Simbolo desconocido: %c\nEn la linea %i\n", c, lx->linea);
    }

    return ret_tok;
}

#define COMO_TEXTO(nombre) #nombre,
static const char *const NOMBRES_TOKENS[] = {
    LISTA_TOKENS(COMO_TEXTO)
};
#undef COMO_TEXTO

#define N_TOKENS (sizeof(NOMBRES_TOKENS) / sizeof(NOMBRES_TOKENS[0]))

const char *nombre_token(TipoToken tipo)
{
    if ((size_t)tipo >= N_TOKENS)
        return "TOK_???";
    return NOMBRES_TOKENS[tipo];
}

static void imprimir_token(Token t)
{
    if (t.tipo == TOK_NEWLINE)
        printf("%d %s \"\\n\"\n", t.linea, nombre_token(t.tipo));
    else
        printf("%d %s \"%.*s\"\n", t.linea, nombre_token(t.tipo), t.longitud, t.inicio);
}

static void meter_token(ListaTokens* lista_tokens, Token token)
{
    if(lista_tokens->elementos == lista_tokens->capacidad)
    {
        size_t nueva_capacidad;
        if (lista_tokens->capacidad == 0)
            nueva_capacidad = 4;
        else
            nueva_capacidad = lista_tokens->capacidad * 2;

        Token *nuevos = realloc(lista_tokens->tokens,
                                nueva_capacidad * sizeof *lista_tokens->tokens);
        if (nuevos == NULL)
        {
            fprintf(stderr, "*A* fallado un realloc haciendo crecer la lista de los tokens\n");
            exit(EXIT_FAILURE);
        }

        lista_tokens->tokens = nuevos;
        lista_tokens->capacidad = nueva_capacidad;
    }

    lista_tokens->tokens[lista_tokens->elementos] = token;
    lista_tokens->elementos++;
}

ListaTokens lexer_texto(char *buffer, int linea, bool imprimir)
{
    ListaTokens lista_tokens = {0};

    Lexer lx;
    iniciar_lexer(&lx, buffer);
    lx.linea = linea;

    Token t;

    do {
        t = siguiente_token(&lx);
        if (imprimir)
            imprimir_token(t);

        meter_token(&lista_tokens, t);
    } while (t.tipo != TOK_EOF && t.tipo != TOK_ERROR);

    if (t.tipo == TOK_ERROR)
    {
        if (!imprimir)
        {
            error_prefijo(t.linea);
            printf("error lexico cerca de \"%.*s\"\n", t.longitud, t.inicio);
        }

        free(lista_tokens.tokens);
        free(buffer);
        return (ListaTokens){0};
    }

    // Los tokens apuntan al buffer, lo libera el driver
    lista_tokens.fuente = buffer;
    return lista_tokens;
}

ListaTokens lexer_main(char *texto_archivo, bool imprimir)
{
    char *buffer = leer_archivo_completo(texto_archivo);
    if (buffer == NULL)
        return (ListaTokens){0};

    return lexer_texto(buffer, 1, imprimir);
}