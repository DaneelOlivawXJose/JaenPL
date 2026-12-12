#include <stdio.h>
#include <stdbool.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

#include "driver.h"
#include "lexer.h"

#define DEPURAR(...) fprintf(stderr, __VA_ARGS__)

// Admito exponentes con **
// Cambio, ahora delimita :, como en pyhton las funciones

/*

    siguiente_token()
│
├── 1. SALTAR lo que no es token
│      mientras mirar() sea ' ', '\t' o '\r'          → avanzar()
│      si es "//"                                      → avanzar hasta '\n' (sin comerlo)
│      si es "/*"                                      → avanzar hasta 
│                                                        (si llega a '\0' → ERROR: comentario sin cerrar)
│
├── 2. inicio = actual                    ← aquí empieza el token
│
├── 3. ¿mirar() == '\0'?  ──sí──  token EOF
│
├── 4. c = avanzar()                      ← el PRIMER carácter decide la rama
│
├── ¿c es letra o '_'?
│     └── mientras mirar() sea letra, dígito o '_'  → avanzar()
│         ¿el lexema es palabra reservada?
│             sí → token de esa palabra (IF, WHILE, TIPO_U64, AND...)
│             no → IDENT
│
├── ¿c es dígito?
│     └── ¿c == '0' y mirar() es 'x' o 'b'?  → hexadecimal / binario
│         mientras mirar() sea dígito o '_'   → avanzar()
│         ¿mirar() == '.' y mirar_siguiente() es dígito?
│             sí → avanzar() el '.' y los decimales (y el exponente 'e') → FLOTANTE
│             no → ENTERO
│
├── ¿c == '"'?
│     └── mientras mirar() != '"'
│             si es '\\' → avanzar() dos veces (el escape completo)
│             si es '\0' → ERROR: string sin cerrar
│         avanzar() la '"' de cierre → STRING
│
├── ¿c == '\''?  → igual que el string, pero para un carácter → CHAR
│
├── ¿c == '\n'?  → linea++  → NEWLINE
│
├── RAMA DE SÍMBOLOS (switch sobre c):
│     '(' → PAREN_ABRE      ')' → PAREN_CIERRA --
│     '{' → LLAVE_ABRE      '}' → LLAVE_CIERRA --
│     ','  → COMA           '~' → NOT_BITS  --
│
│     '+' → coincide('+') ? MAS_MAS --
│         : coincide('=') ? MAS_IGUAL --
│         :                 MAS --
│     '-' → igual: MENOS_MENOS / MENOS_IGUAL / MENOS --
│     '*' → coincide('=') ? POR_IGUAL   : POR --
│     '/' → coincide('=') ? ENTRE_IGUAL : ENTRE --
│     '%' → coincide('=') ? RESTO_IGUAL : RESTO --
│     '=' → coincide('=') ? IGUAL_IGUAL : IGUAL --
│     '!' → coincide('=') ? DISTINTO    : ERROR --
│     ':' → coincide('=') ? DECLARA     : ERROR --
│     '<' → coincide('<') ? (coincide('=') ? SHL_IGUAL : SHL)
│         : coincide('=') ? MENOR_IGUAL
│         :                 MENOR
│     '>' → igual que '<', con SHR / MAYOR_IGUAL / MAYOR
│     '&' '|' '^' → con '=' o solos
│
└── cualquier otro carácter → ERROR: "carácter inesperado 'X' en la línea N"
*/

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

static char mirar_n(Lexer *lx, int n)
{
    if (fin(lx)) return '\0';
    return lx->actual[n];
}

static char avanzar(Lexer *lx)
{
    char c = *lx->actual;             // 1) me guardo el carácter
    lx->actual++;                     // 2) muevo el dedo
    return c;                         // 3) devuelvo lo que había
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
        DEPURAR("NO se puede abrir el archivo PERRRRROOOOOO");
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
    rewind(archivo_jaen);

    char* buffer = malloc((tam+1) * sizeof(char));
    size_t leidos = fread(buffer, sizeof(char), tam, archivo_jaen);
    buffer[leidos] = '\0';

    fclose(archivo_jaen);
    return buffer;
}

void lexer_init(Lexer *lx, const char *fuente)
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

void analizar_comentarios(Lexer* lx, int* flag)
{
    // Comentario en linea
    if(mirar(lx) == 'H' && mirar_siguiente(lx) == 'H' && mirar_n(lx, 2) != '8')
    {
        DEPURAR("  %i  Comentario en linea HH \n", lx->linea);
        *flag = 1;
        // Avanzo hasta \n
        while(mirar(lx) != '\n' && mirar(lx) != '\0')
        {
            avanzar(lx);
        }
    }

    // Comentario de varias lineas
    if(mirar(lx) == 'H' && mirar_siguiente(lx) == 'H' && mirar_n(lx, 2) == '8' && mirar_n(lx, 3) == '8')
    {
        DEPURAR("  %i  Comentario en varias lineas HH88 .... 88HH \n", lx->linea);
        // Avanzo hasta cerrar el comentario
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
                        DEPURAR("str mal declarado, minusvalido de mierda\n");
                        lx->actual = lx->inicio + 1;
                        ret_tok = crear_token(lx, TOK_ERROR);
                        *flag = 1;
                        return ret_tok;
                    }

                    if (mirar(lx) == '\\')
                    {
                        avanzar(lx);                                   // la barra
                        if (mirar(lx) == '\0' || mirar(lx) == '\n')
                        {
                            *flag = 1;
                            DEPURAR("...");
                            lx->actual = lx->inicio + 1;
                            return crear_token(lx, TOK_ERROR);
                        }
                        avanzar(lx);                                   // lo escapado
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
                        DEPURAR("char mal declarado, minusvalido de mierda\n");
                        lx->actual = lx->inicio + 1;
                        ret_tok = crear_token(lx, TOK_ERROR);
                        *flag = 1;
                        return ret_tok;
                    }

                    if (mirar(lx) == '\\')
                    {
                        avanzar(lx);                                   // la barra
                        if (mirar(lx) == '\0' || mirar(lx) == '\n')
                        {
                            *flag = 1;
                            DEPURAR("...");
                            lx->actual = lx->inicio + 1;
                            return crear_token(lx, TOK_ERROR);
                        }
                        avanzar(lx);                                   // lo escapado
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

// Se llama con lx->inicio ya puesto y mirar() sobre el primer dígito.
static Token leer_numero(Lexer *lx)
{
    TokenKind tipo = TOK_INT_LITERAL;

    if (mirar(lx) == '0' && (mirar_siguiente(lx) == 'x' || mirar_siguiente(lx) == 'b'))
    {
        // ---- HEXADECIMAL o BINARIO ----
        int base = (mirar_siguiente(lx) == 'x') ? 16 : 2;
        tipo     = (base == 16) ? TOK_HEX_LITERAL : TOK_BIN_LITERAL;
        avanzar(lx);                                   // '0'
        avanzar(lx);                                   // 'x' o 'b'

        bool hay_digitos = false;
        while (es_digito_base(mirar(lx), base))
        {
            if (mirar(lx) != '_')
                hay_digitos = true;
            avanzar(lx);
        }

        if (!hay_digitos)                              // "0x", "0b", "0x__"
        {
            lx->actual = lx->inicio + 2;               // lexema = solo "0x" / "0b"
            DEPURAR("Linea %d: '%.2s' sin digitos detras\n", lx->linea, lx->inicio);
            return crear_token(lx, TOK_ERROR);
        }
    }
    else
    {
        // ---- ENTERO o DECIMAL ----
        while (es_digito_base(mirar(lx), 10))
            avanzar(lx);

        // Solo es decimal si detrás del '.' hay un dígito: "1." NO lo es
        if (mirar(lx) == '.' && isdigit((unsigned char)mirar_siguiente(lx)))
        {
            tipo = TOK_DECIMAL_LITERAL;
            avanzar(lx);                               // '.'
            while (isdigit((unsigned char)mirar(lx)))
                avanzar(lx);
        }
    }

    // Número pegado a letras o dígitos que no tocan: 0b102, 0xFG, 12abc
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

    const char *apertura = lx->actual;
    int linea_apertura = lx->linea;
    while(true)
    {
        // 1) PRIMERO SALTO LOS ESPACIOS PARA IR AL INICIO DEL TOKEN
        if(mirar(lx) == ' ' || mirar(lx) == '\t' || mirar(lx) == '\r')
        {
            avanzar(lx);
            continue;
        }

        // 2) ANALIZO LOS COMENTARIOS CON HH, HH88 ... 88HH
        int flag_coments = 2;
        analizar_comentarios(lx, &flag_coments);
        if (flag_coments == 0)
        {
            DEPURAR("Te has dejado un comentario sin cerrar puto subnormal de los cojones\n");
            lx->inicio = apertura;
            lx->actual = apertura + 4;          // lexema = "HH88"
            lx->linea  = linea_apertura;
            ret_tok = crear_token(lx, TOK_ERROR);
            return ret_tok;
        } else if (flag_coments == 1) {
            continue;
        } else {
            break;
        }
    }
    

    // 3) ARBOL DE DECISIONES
    // Inicializamos el token
    lx->inicio = lx->actual;
    char c = mirar(lx);
    if (c == '\0')
    {
        ret_tok = crear_token(lx, TOK_EOF);
        return ret_tok;
    }

    // ES LETRA O _ -> PALABRA RESERVADA O VARIABLE
    if(isalpha(c) || c == '_')
    {
        // leer hasta que se termine la palabra reservada
        while(isalpha(mirar(lx)) || isdigit(mirar(lx)) || mirar(lx) == '_')
        {
            avanzar(lx);
        }

        // Tenemos el lexema de palabra reservada, recorremos el array
        for (unsigned int i = 0; i < N_RESERVADAS; i++)
        {
            if (lexema_es(lx, reservadas[i].texto))
            {
                ret_tok = crear_token(lx, reservadas[i].tipo);
                return ret_tok;
            }
        }

        // Si no es una palabra reservada, es un identifier
        ret_tok = crear_token(lx, TOK_IDENTIFIER);
        return ret_tok;
    }

    // Empieza por digito: Es un numero
   // flag_tok = 0 --> bin
   // flag_tok = 1 --> hex
   // flag_tok = 2 --> decimal
   // flag_tok = 3 --> entero

    int flag_tok = 3;

    if (isdigit((unsigned char)c))
        return leer_numero(lx);

    // RAMA DE SIMBOLOS
    //avanzar(lx);
    int flag_simbolos = 0;
    ret_tok = analizar_simbolos(lx, &flag_simbolos);
    
    if(flag_simbolos == 0)
    {
        avanzar(lx);
        ret_tok = crear_token(lx, TOK_ERROR);
        DEPURAR("Simbolo desconocido, gilipollas de los putos cojones chupapollas: %c\nEn la linea %i\n", c, lx->linea);
    }
    
    return ret_tok;
}

#define COMO_TEXTO(nombre) #nombre,
static const char *const NOMBRES_TOKENS[] = {
    LISTA_TOKENS(COMO_TEXTO)
};
#undef COMO_TEXTO

#define N_TOKENS (sizeof(NOMBRES_TOKENS) / sizeof(NOMBRES_TOKENS[0]))

const char *nombre_token(TokenKind tipo)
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

int lexer_main(char *archivo_jaen_text)
{
    char *buffer = leer_archivo_completo(archivo_jaen_text);
    if (buffer == NULL)
        return 1;

    Lexer lx;
    lexer_init(&lx, buffer);

    Token t;
    do {
        t = siguiente_token(&lx);
        imprimir_token(t);
    } while (t.tipo != TOK_EOF && t.tipo != TOK_ERROR);

    free(buffer);
    return (t.tipo == TOK_ERROR) ? 1 : 0;
}