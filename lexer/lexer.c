#include <stdio.h>
#include <stdbool.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

#include "driver.h"
#include "lexer.h"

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
├── 3. ¿mirar() == '\0'?  ──sí──▶  token EOF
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
│     '(' → PAREN_ABRE      ')' → PAREN_CIERRA
│     '{' → LLAVE_ABRE      '}' → LLAVE_CIERRA
│     ','  → COMA           '~' → NOT_BITS
│
│     '+' → coincide('+') ? MAS_MAS
│         : coincide('=') ? MAS_IGUAL
│         :                 MAS
│     '-' → igual: MENOS_MENOS / MENOS_IGUAL / MENOS
│     '*' → coincide('=') ? POR_IGUAL   : POR
│     '/' → coincide('=') ? ENTRE_IGUAL : ENTRE
│     '%' → coincide('=') ? RESTO_IGUAL : RESTO
│     '=' → coincide('=') ? IGUAL_IGUAL : IGUAL
│     '!' → coincide('=') ? DISTINTO    : ERROR (en Jaén se usa 'not')
│     ':' → coincide('=') ? DECLARA     : ERROR (':' suelto no existe en v0.1)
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
        printf("  %i  Comentario en linea HH \n", lx->linea);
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
        printf("  %i  Comentario en varias lineas HH88 .... 88HH \n", lx->linea);
        // Avanzo hasta cerrar el comentario
        while(!(mirar(lx) == '8' && mirar_siguiente(lx) == '8' && mirar_n(lx, 2) == 'H' && mirar_n(lx, 3) == 'H'))
        {
            if (mirar_siguiente(lx) == '\0')
            {
                *flag = 0;
                return;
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
        if(simbolos[i].texto == c)
        {
            avanzar(lx);
            ret_tok = crear_token(lx, simbolos[i].tipo);
            *flag = 1;

            if (c == '\n')
                lx->linea++;
            return ret_tok;
        }
    }
    *flag = 0;
}

Token siguiente_token(Lexer* lx)
{
    Token ret_tok;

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
            printf("Te has dejado un comentario sin cerrar puto subnormal de los cojones\n");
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

    if (isdigit(c))
    {
        // Binario
        if (c == '0' && mirar_siguiente(lx) == 'b')
        {
            avanzar(lx);
            avanzar(lx);
            flag_tok = 0;
        }

        // Hexadecimal
        if (c == '0' && mirar_siguiente(lx) == 'x')
        {
            avanzar(lx);
            avanzar(lx);
            flag_tok = 1;
        }

        while(isdigit(mirar(lx)) || mirar(lx) == '_' || 
            (flag_tok == 1 && (mirar(lx) == 'A' || mirar(lx) == 'B' ||mirar(lx) == 'C' || mirar(lx) == 'D' || mirar(lx) == 'E' || mirar(lx) == 'F' ||
            mirar(lx) == 'a' || mirar(lx) == 'b' ||mirar(lx) == 'c' || mirar(lx) == 'd' || mirar(lx) == 'e' || mirar(lx) == 'f' ) ) 
        )
        {
            avanzar(lx);
        }

        // decimal
        if (mirar(lx) == '.')
        {
            flag_tok = 2;
            // Avanzo los decimales
            avanzar(lx);
            while(isdigit(mirar(lx)))
            {
                avanzar(lx);
            }
        } else {
            // entero
            if (flag_tok != 0 && flag_tok != 1)
                flag_tok = 3;
        }

        if (flag_tok == 0)
        {
            ret_tok = crear_token(lx, TOK_BIN);
        } else if (flag_tok == 1) {
            ret_tok = crear_token(lx, TOK_HEX);
        } else if (flag_tok == 2) {
            ret_tok = crear_token(lx, TOK_DECIMAL);
        } else if (flag_tok == 3) {
            ret_tok = crear_token(lx, TOK_INT);
        }
         
        return ret_tok;
    }

    // RAMA DE SIMBOLOS
    //avanzar(lx);
    int flag_simbolos = 0;
    ret_tok = analizar_simbolos(lx, &flag_simbolos);
    
    if(flag_simbolos == 0)
    {
        avanzar(lx);
        ret_tok = crear_token(lx, TOK_ERROR);
    }
    
    return ret_tok;
}

char* nombre_token(TokenKind tipo)
{
    if (tipo == TOK_IDENTIFIER)
    {
        return "TOK_IDENTIFIER";
    } else if (tipo == CONSTANT) {
        return "CONSTANT";
    } else if (tipo == TOK_IF) {
        return "TOK_IF";
    } else if (tipo == TOK_WHILE) {
        return "TOK_WHILE";
    }else if (tipo == TOK_U4) {
        return "TOK_U4";
    }else if (tipo == TOK_U8) {
        return "TOK_U8";
    }else if (tipo == TOK_OPEN_PARENTHESIS) {
        return "TOK_OPEN_PARENTHESIS";
    } else if (tipo == TOK_CLOSE_PARENTHESIS) {
        return "TOK_CLOSE_PARENTHESIS";
    } else if (tipo == TOK_OPEN_BRACE) {
        return "TOK_OPEN_BRACE";
    } else if (tipo == TOK_CLOSE_BRACE) {
        return "TOK_CLOSE_BRACE";
    } else if (tipo == TOK_EOF) {
        return "TOK_EOF";
    } else if (tipo == TOK_DEBUG) {
        return "TOK_DEBUG";
    } else if (tipo == TOK_RET) {
        return "TOK_RET";
    } else if (tipo == TOK_HEX) {
        return "TOK_HEX";
    } else if (tipo == TOK_BIN) {
        return "TOK_BIN";
    } else if (tipo == TOK_INT) {
        return "TOK_INT";
    } else if (tipo == TOK_DECIMAL) {
        return "TOK_DECIMAL";
    } else if (tipo == TOK_RET) {
        return "TOK_RET";
    } else if (tipo == TOK_NEWLINE) {
        return "TOK_NEWLINE";
    } else {
        return "TOK_ERROR";
    }
}

int lexer_main(char* archivo_jaen_text)
{
    // Guardo en buffer el contenido de .jaen
    char* buffer = leer_archivo_completo(archivo_jaen_text);

    // Inicializo el lexer
    Lexer lx;
    lexer_init(&lx, buffer);

    // Array de tokens para el parsing tree
    Token t;
    do {
        // Leo token
        t = siguiente_token(&lx);

        // Printeo de momento, habria que hacer realloc y guardar en un array
            if (t.tipo == TOK_NEWLINE)
            {
                printf("%3d  %-14s  \"SALTO\"\n", t.linea, nombre_token(t.tipo));
            } else if (t.tipo == TOK_ERROR) {
                printf("%3d  TOK_ERROR  caracter inesperado (codigo %d)\n", t.linea, (unsigned char)t.inicio[0]);
            } else {
                printf("%3d  %-14s  \"%.*s\"\n", t.linea, nombre_token(t.tipo), t.longitud, t.inicio);
            }
    } while (t.tipo != TOK_EOF && t.tipo != TOK_ERROR);
    

    free(buffer);
    return 0;
}