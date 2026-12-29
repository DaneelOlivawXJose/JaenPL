
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "parser.h"
#include "../lexer/lexer.h"
#include "./ast.h"
#include "../errores/errores.h"

static Tipo tipo_de_token(TipoToken token)
{
    switch (token)
    {
    case TOK_U1:   return TIPO_U1;
    case TOK_U2:   return TIPO_U2;
    case TOK_U4:   return TIPO_U4;
    case TOK_U8:   return TIPO_U8;
    case TOK_U16:  return TIPO_U16;
    case TOK_U32:  return TIPO_U32;
    case TOK_U64:  return TIPO_U64;

    case TOK_I2:   return TIPO_I2;
    case TOK_I4:   return TIPO_I4;
    case TOK_I8:   return TIPO_I8;
    case TOK_I16:  return TIPO_I16;
    case TOK_I32:  return TIPO_I32;
    case TOK_I64:  return TIPO_I64;

    case TOK_F16:  return TIPO_F16;
    case TOK_F32:  return TIPO_F32;
    case TOK_F64:  return TIPO_F64;

    case TOK_BOOL: return TIPO_BOOL;
    case TOK_CHAR: return TIPO_CHAR;
    case TOK_STR:  return TIPO_STR;

    default:       return TIPO_NINGUNO;
    }
}

// Mira n tokens por delante, sin avanzar
static Token mirar(EstadoParser* parser, size_t n)
{
    size_t i = parser->pos + n;
    size_t ultimo = parser->lista_tokens.elementos - 1;

    if (i > ultimo)
        i = ultimo;

    return parser->lista_tokens.tokens[i];
}

static bool es(EstadoParser* parser, TipoToken tipo)
{
    return mirar(parser, 0).tipo == tipo;
}

static bool es_tipo_variable(EstadoParser* parser)
{
    return es(parser, TOK_STRUCT) || tipo_de_token(mirar(parser, 0).tipo) != TIPO_NINGUNO;
}

// Devuelve el token actual y avanza
static Token avanzar(EstadoParser* parser)
{
    Token actual = mirar(parser, 0);

    if (actual.tipo != TOK_EOF)
        parser->pos++;

    return actual;
}

static _Noreturn void error_se_esperaba(EstadoParser* parser, const char* esperado)
{
    Token t = mirar(parser, 0);
    if (t.tipo == TOK_NEWLINE)
        error_linea(t.linea, "se esperaba %s y se encontro TOK_NEWLINE \"\\n\"", esperado);
    error_linea(t.linea, "se esperaba %s y se encontro %s \"%.*s\"",
                esperado, nombre_token(t.tipo), t.longitud, t.inicio);
}

// Avanza si es de ese tipo; si no, error
static Token esperar(EstadoParser* parser, TipoToken tipo)
{
    if (!es(parser, tipo))
        error_se_esperaba(parser, nombre_token(tipo));

    return avanzar(parser);
}

static void esperar_fin_linea(EstadoParser* parser)
{
    if (es(parser, TOK_EOF))
        return;     // lo necesita parsear_programa

    esperar(parser, TOK_NEWLINE);
}

static Nodo* parsear_import(EstadoParser* parser)
{
    Nodo* import = ast_nuevo_nodo(NODO_IMPORT, mirar(parser, 0).linea);

    esperar(parser, TOK_IMPORT);

    Token tok_ruta = esperar(parser, TOK_STR_LITERAL);
    import->import.ruta = ast_copiar_texto(tok_ruta.inicio + 1, tok_ruta.longitud - 2);

    esperar_fin_linea(parser);

    return import;
}

static bool es_declaracion(EstadoParser* parser, int* tipo)
{
    size_t i = es(parser, TOK_CONST) ? 1 : 0;
    TipoToken primero = mirar(parser, i).tipo;

    if (primero == TOK_IDENTIFIER && mirar(parser, i + 1).tipo == TOK_DOS_PUNTOS_IGUAL)
    {
        *tipo = 1;
        return true;
    }

    *tipo = 0;
    if (i == 1)
        return true;

    // Con un ( detras del nombre es una funcion
    if (es_tipo_variable(parser))
    {
        i = primero == TOK_STRUCT ? 2 : 1;
        if (mirar(parser, i).tipo == TOK_OPEN_CORCHETE)
        {
            while (mirar(parser, i).tipo != TOK_CLOSE_CORCHETE &&
                   mirar(parser, i).tipo != TOK_NEWLINE && mirar(parser, i).tipo != TOK_EOF)
                i++;
            i++;
        }
        if (mirar(parser, i + 1).tipo != TOK_OPEN_PARENTHESIS)
            return true;
    }

    *tipo = -1;
    return false;
}

// EXPRESIONES

static Nodo* parsear_expresion(EstadoParser* parser);

static _Noreturn void error_en(int linea, const char* mensaje)
{
    error_linea(linea, "%s", mensaje);
}

static uint64_t valor_entero(Token t, uint64_t base)
{
    uint64_t valor = 0;
    int i = (base == 10) ? 0 : 2;

    for (; i < t.longitud; i++)
    {
        char c = t.inicio[i];
        if (c == '_')
            continue;

        uint64_t digito;
        if (c >= '0' && c <= '9')      digito = (uint64_t)(c - '0');
        else if (c >= 'a' && c <= 'f') digito = (uint64_t)(c - 'a') + 10;
        else                           digito = (uint64_t)(c - 'A') + 10;

        if (valor > (UINT64_MAX - digito) / base)
            error_en(t.linea, "el numero no cabe en 64 bits");
        valor = valor * base + digito;
    }
    return valor;
}

static uint32_t valor_char(Token t)
{
    const unsigned char* p   = (const unsigned char*)t.inicio + 1;
    const unsigned char* fin = (const unsigned char*)t.inicio + t.longitud - 1;
    uint32_t codigo = 0;

    if (p == fin)
        error_en(t.linea, "char vacio");

    if (*p == '\\')
    {
        p++;
        switch (*p)
        {
        case 'n':  codigo = '\n'; break;
        case 't':  codigo = '\t'; break;
        case 'r':  codigo = '\r'; break;
        case '0':  codigo = '\0'; break;
        case '\\': codigo = '\\'; break;
        case '\'': codigo = '\''; break;
        case '"':  codigo = '"';  break;
        default:   error_en(t.linea, "secuencia de escape desconocida");
        }
        p++;
    }
    else
    {
        // UTF-8: el primer byte dice cuantos vienen detras
        int extra = 0;
        if (*p < 0x80)      { codigo = *p; }
        else if (*p < 0xE0) { codigo = *p & 0x1F; extra = 1; }
        else if (*p < 0xF0) { codigo = *p & 0x0F; extra = 2; }
        else                { codigo = *p & 0x07; extra = 3; }
        p++;
        for (; extra > 0 && p < fin; extra--, p++)
            codigo = (codigo << 6) | (*p & 0x3F);
    }

    if (p != fin)
        error_en(t.linea, "un char solo puede tener un caracter");
    return codigo;
}

static Nodo* parsear_literal(EstadoParser* parser)
{
    Token t = avanzar(parser);
    Nodo* n = ast_nuevo_nodo(NODO_LITERAL, t.linea);

    switch (t.tipo)
    {
    case TOK_INT_LITERAL:
        n->literal.clase  = LIT_ENTERO;
        n->literal.entero = valor_entero(t, 10);
        break;
    case TOK_HEX_LITERAL:
        n->literal.clase  = LIT_ENTERO;
        n->literal.entero = valor_entero(t, 16);
        break;
    case TOK_BIN_LITERAL:
        n->literal.clase  = LIT_ENTERO;
        n->literal.entero = valor_entero(t, 2);
        break;
    case TOK_DECIMAL_LITERAL:
    {
        // En C no valen los _
        char* texto = ast_copiar_texto(t.inicio, (size_t)t.longitud);
        char* destino = texto;
        for (char* origen = texto; *origen != '\0'; origen++)
            if (*origen != '_')
                *destino++ = *origen;
        *destino = '\0';
        n->literal.clase = LIT_DECIMAL;
        n->literal.texto = texto;
        break;
    }
    case TOK_CHAR_LITERAL:
        n->literal.clase  = LIT_CHAR;
        n->literal.codigo = valor_char(t);
        break;
    case TOK_STR_LITERAL:
        n->literal.clase = LIT_STR;
        n->literal.texto = ast_copiar_texto(t.inicio + 1, (size_t)t.longitud - 2);
        break;
    case TOK_INF:
        n->literal.clase = LIT_INF;
        break;
    default:
        n->literal.clase     = LIT_BOOL;
        n->literal.booleano  = (t.tipo == TOK_TRUE);
        break;
    }
    return n;
}

static bool es_entero_solo(EstadoParser* parser)
{
    TipoToken tipo = mirar(parser, 0).tipo;
    TipoToken detras = mirar(parser, 1).tipo;
    return (tipo == TOK_INT_LITERAL || tipo == TOK_HEX_LITERAL || tipo == TOK_BIN_LITERAL) &&
           (detras == TOK_COMA || detras == TOK_CLOSE_CORCHETE);
}

// tipo = base [ "[" tamanos "]" ]
static TipoDato parsear_tipo(EstadoParser* parser, bool sin_tamanos)
{
    if (!es_tipo_variable(parser))
        error_se_esperaba(parser, "un tipo");

    TipoDato tipo = {0};
    Forma* forma = &tipo.forma;
    if (es(parser, TOK_STRUCT))
    {
        avanzar(parser);
        Token tok_nombre = esperar(parser, TOK_IDENTIFIER);
        tipo.base = TIPO_STRUCT;
        tipo.nombre = ast_copiar_texto(tok_nombre.inicio, (size_t)tok_nombre.longitud);
    }
    else
    {
        tipo.base = tipo_de_token(avanzar(parser).tipo);
    }

    if (!es(parser, TOK_OPEN_CORCHETE))
        return tipo;

    // f32[] es 1 dimension, f32[,] son 2
    TipoToken detras = mirar(parser, 1).tipo;
    if (sin_tamanos && (detras == TOK_CLOSE_CORCHETE || detras == TOK_COMA))
    {
        avanzar(parser);
        forma->abierta = true;
        forma->cantidad = 1;
        while (es(parser, TOK_COMA))
        {
            if (forma->cantidad == MAX_DIMENSIONES)
                error_en(mirar(parser, 0).linea, "un array puede tener 8 dimensiones como mucho");
            avanzar(parser);
            forma->cantidad++;
        }
        esperar(parser, TOK_CLOSE_CORCHETE);
        return tipo;
    }

    uint64_t elementos = 1;
    bool faltan = false;
    Nodo* medidas = ast_nuevo_nodo(NODO_LISTA, mirar(parser, 0).linea);
    do
    {
        avanzar(parser);

        Token tok_tamano = mirar(parser, 0);
        switch (tok_tamano.tipo)
        {
        case TOK_INT_LITERAL:
        case TOK_HEX_LITERAL:
        case TOK_BIN_LITERAL:
        case TOK_IDENTIFIER:
        case TOK_OPEN_PARENTHESIS:
            break;
        default:
            error_se_esperaba(parser, "el tamano del array, un numero entero");
        }
        if (forma->cantidad == MAX_DIMENSIONES)
            error_en(tok_tamano.linea, "un array puede tener 8 dimensiones como mucho");

        bool escrito = es_entero_solo(parser);
        Nodo* medida = parsear_expresion(parser);
        lista_agregar(&medidas->lista.elementos, medida);
        if (escrito)
        {
            uint64_t valor = medida->literal.entero;
            if (valor == 0)
                error_en(tok_tamano.linea, "un array tiene que tener al menos un elemento");
            if (valor > INT32_MAX / elementos)
                error_en(tok_tamano.linea, "el array es demasiado grande");
            elementos *= valor;
            forma->tamano[forma->cantidad] = (size_t)valor;
        }
        faltan = faltan || !escrito;
        forma->cantidad++;
    } while (es(parser, TOK_COMA));

    esperar(parser, TOK_CLOSE_CORCHETE);
    if (faltan)
        tipo.medidas = medidas;
    else
        ast_liberar(medidas);
    return tipo;
}

static void parsear_expresiones(EstadoParser* parser, ListaNodos* lista)
{
    lista_agregar(lista, parsear_expresion(parser));
    while (es(parser, TOK_COMA))
    {
        avanzar(parser);
        lista_agregar(lista, parsear_expresion(parser));
    }
}

static Nodo* parsear_lista(EstadoParser* parser)
{
    Token apertura = avanzar(parser);
    Nodo* n = ast_nuevo_nodo(NODO_LISTA, apertura.linea);
    n->lista.llaves = (apertura.tipo == TOK_OPEN_LLAVE);

    parsear_expresiones(parser, &n->lista.elementos);
    esperar(parser, n->lista.llaves ? TOK_CLOSE_LLAVE : TOK_CLOSE_CORCHETE);
    return n;
}

static void parsear_indices(EstadoParser* parser, ListaNodos* indices)
{
    esperar(parser, TOK_OPEN_CORCHETE);
    parsear_expresiones(parser, indices);
    esperar(parser, TOK_CLOSE_CORCHETE);
}

static Nodo* nueva_variable(Token nombre)
{
    Nodo* n = ast_nuevo_nodo(NODO_VARIABLE, nombre.linea);
    n->variable.nombre = ast_copiar_texto(nombre.inicio, (size_t)nombre.longitud);
    return n;
}

static Nodo* parsear_sufijos(EstadoParser* parser, Nodo* n)
{
    while (true)
    {
        if (es(parser, TOK_OPEN_CORCHETE))
        {
            Nodo* elemento = ast_nuevo_nodo(NODO_INDICE, n->linea);
            elemento->indice.array = n;
            parsear_indices(parser, &elemento->indice.indices);
            n = elemento;
        }
        else if (es(parser, TOK_PUNTO))
        {
            avanzar(parser);
            Nodo* campo = ast_nuevo_nodo(NODO_CAMPO, n->linea);
            campo->campo.objeto = n;
            Token nombre = esperar(parser, TOK_IDENTIFIER);
            campo->campo.nombre = ast_copiar_texto(nombre.inicio, (size_t)nombre.longitud);
            n = campo;
        }
        else
        {
            return n;
        }
    }
}

static Nodo* parsear_llamada(EstadoParser* parser)
{
    Token nombre = esperar(parser, TOK_IDENTIFIER);
    Nodo* n = ast_nuevo_nodo(NODO_LLAMADA, nombre.linea);
    n->llamada.nombre = ast_copiar_texto(nombre.inicio, (size_t)nombre.longitud);

    esperar(parser, TOK_OPEN_PARENTHESIS);
    if (!es(parser, TOK_CLOSE_PARENTHESIS))
        parsear_expresiones(parser, &n->llamada.argumentos);
    esperar(parser, TOK_CLOSE_PARENTHESIS);
    return n;
}

static Nodo* parsear_primario(EstadoParser* parser)
{
    Token t = mirar(parser, 0);

    switch (t.tipo)
    {
    case TOK_INT_LITERAL:
    case TOK_HEX_LITERAL:
    case TOK_BIN_LITERAL:
    case TOK_DECIMAL_LITERAL:
    case TOK_CHAR_LITERAL:
    case TOK_STR_LITERAL:
    case TOK_TRUE:
    case TOK_FALSE:
    case TOK_INF:
        return parsear_literal(parser);

    case TOK_IDENTIFIER:
    {
        Nodo* n;
        if (mirar(parser, 1).tipo == TOK_OPEN_PARENTHESIS)
            n = parsear_llamada(parser);
        else
            n = nueva_variable(avanzar(parser));
        return parsear_sufijos(parser, n);
    }

    case TOK_OPEN_CORCHETE:
    case TOK_OPEN_LLAVE:
        return parsear_lista(parser);

    case TOK_OPEN_PARENTHESIS:
    {
        avanzar(parser);
        Nodo* dentro = parsear_expresion(parser);
        esperar(parser, TOK_CLOSE_PARENTHESIS);
        return dentro;
    }

    default:
        error_se_esperaba(parser, "una expresion");
    }
}

static Nodo* nuevo_binario(Operador operador, Nodo* izquierda, Nodo* derecha)
{
    Nodo* n = ast_nuevo_nodo(NODO_BINARIO, izquierda->linea);
    n->binario.operador  = operador;
    n->binario.izquierda = izquierda;
    n->binario.derecha   = derecha;
    return n;
}

static Nodo* parsear_unario(EstadoParser* parser)
{
    Operador operador;
    switch (mirar(parser, 0).tipo)
    {
    case TOK_MENOS:    operador = OP_NEGATIVO; break;
    case TOK_NOT:      operador = OP_NO;       break;
    case TOK_NOT_BITS: operador = OP_NOT_BITS; break;
    default:
    {
        Nodo* base = parsear_primario(parser);
        if (!es(parser, TOK_ELEVADO))
            return base;
        avanzar(parser);
        return nuevo_binario(OP_POT, base, parsear_unario(parser));
    }
    }

    Token t = avanzar(parser);
    Nodo* n = ast_nuevo_nodo(NODO_UNARIO, t.linea);
    n->unario.operador = operador;
    n->unario.operando = parsear_unario(parser);
    return n;
}

// De menos a mas prioridad
typedef enum {
    NIVEL_O_LOGICO, NIVEL_Y_LOGICO, NIVEL_COMPARACION, NIVEL_O_BITS, NIVEL_XOR_BITS,
    NIVEL_Y_BITS, NIVEL_DESPLAZAMIENTO, NIVEL_SUMA, NIVEL_PRODUCTO, NIVEL_UNARIO
} Nivel;

static bool operador_de_nivel(TipoToken token, Nivel nivel, Operador* operador)
{
    static const struct { TipoToken token; Nivel nivel; Operador operador; } tabla[] = {
        { TOK_OR_OR,             NIVEL_O_LOGICO,       OP_O           },
        { TOK_AND_AND,           NIVEL_Y_LOGICO,       OP_Y           },
        { TOK_IGUAL_IGUAL,       NIVEL_COMPARACION,    OP_IGUAL       },
        { TOK_EXCLAMACION_IGUAL, NIVEL_COMPARACION,    OP_DISTINTO    },
        { TOK_MENOR,             NIVEL_COMPARACION,    OP_MENOR       },
        { TOK_MENOR_IGUAL,       NIVEL_COMPARACION,    OP_MENOR_IGUAL },
        { TOK_MAYOR,             NIVEL_COMPARACION,    OP_MAYOR       },
        { TOK_MAYOR_IGUAL,       NIVEL_COMPARACION,    OP_MAYOR_IGUAL },
        { TOK_OR,                NIVEL_O_BITS,         OP_OR_BITS     },
        { TOK_XOR,               NIVEL_XOR_BITS,       OP_XOR_BITS    },
        { TOK_AND,               NIVEL_Y_BITS,         OP_AND_BITS    },
        { TOK_SHL,               NIVEL_DESPLAZAMIENTO, OP_SHL         },
        { TOK_SHR,               NIVEL_DESPLAZAMIENTO, OP_SHR         },
        { TOK_MAS,               NIVEL_SUMA,           OP_SUMA        },
        { TOK_MENOS,             NIVEL_SUMA,           OP_RESTA       },
        { TOK_POR,               NIVEL_PRODUCTO,       OP_MUL         },
        { TOK_ENTRE,             NIVEL_PRODUCTO,       OP_DIV         },
        { TOK_RESTO,             NIVEL_PRODUCTO,       OP_RESTO       },
    };

    for (size_t i = 0; i < sizeof tabla / sizeof tabla[0]; i++)
    {
        if (tabla[i].token == token && tabla[i].nivel == nivel)
        {
            *operador = tabla[i].operador;
            return true;
        }
    }
    return false;
}

static Nodo* parsear_nivel(EstadoParser* parser, Nivel nivel)
{
    if (nivel == NIVEL_UNARIO)
        return parsear_unario(parser);

    Nodo* izquierda = parsear_nivel(parser, nivel + 1);

    Operador operador;
    while (operador_de_nivel(mirar(parser, 0).tipo, nivel, &operador))
    {
        avanzar(parser);
        Nodo* derecha = parsear_nivel(parser, nivel + 1);
        izquierda = nuevo_binario(operador, izquierda, derecha);

        if (nivel == NIVEL_COMPARACION)
            break;      // a < b < c no se permite
    }
    return izquierda;
}

static Nodo* parsear_expresion(EstadoParser* parser)
{
    return parsear_nivel(parser, NIVEL_O_LOGICO);
}

static Nodo* parsear_declaracion_variable(EstadoParser* parser, int tipo_declr)
{
    Nodo* decl_var = ast_nuevo_nodo(NODO_DECL_VAR, mirar(parser, 0).linea);

    if (es(parser, TOK_CONST))
    {
        avanzar(parser);
        decl_var->decl_var.constante = true;
    }

    if (tipo_declr == 0)
    {
        decl_var->decl_var.tipo = parsear_tipo(parser, true);

        Token tok_nombre = esperar(parser, TOK_IDENTIFIER);
        decl_var->decl_var.nombre = ast_copiar_texto(tok_nombre.inicio, tok_nombre.longitud);

        if (es(parser, TOK_IGUAL))
        {
            avanzar(parser);
            decl_var->decl_var.valor = parsear_expresion(parser);
        }
        else if (decl_var->decl_var.constante)
        {
            error_en(tok_nombre.linea, "a una const hay que darle su valor al declararla");
        }
    } else if (tipo_declr == 1) {
        decl_var->decl_var.tipo.base = TIPO_NINGUNO;

        Token tok_nombre = esperar(parser, TOK_IDENTIFIER);
        decl_var->decl_var.nombre = ast_copiar_texto(tok_nombre.inicio, tok_nombre.longitud);

        esperar(parser, TOK_DOS_PUNTOS_IGUAL);
        decl_var->decl_var.valor = parsear_expresion(parser);
    } else {
        exit(-5);
    }

    esperar_fin_linea(parser);

    return decl_var;
}

// FUNCIONES

static Nodo* parsear_sentencia(EstadoParser* parser);

static void quitar_saltos_linea(EstadoParser* parser)
{
    while(es(parser, TOK_NEWLINE))
    {
        avanzar(parser);
    }
}

// Para en end, elsif o else
static Nodo* parsear_cuerpo(EstadoParser* parser, int linea)
{
    Nodo* bloque = ast_nuevo_nodo(NODO_BLOQUE, linea);

    quitar_saltos_linea(parser);
    while (!es(parser, TOK_END) && !es(parser, TOK_ELSIF) &&
           !es(parser, TOK_ELSE) && !es(parser, TOK_EOF))
    {
        lista_agregar(&bloque->bloque.sentencias, parsear_sentencia(parser));
        quitar_saltos_linea(parser);
    }
    return bloque;
}

static Nodo* parsear_dos_puntos_cuerpo(EstadoParser* parser)
{
    Token dos_puntos = esperar(parser, TOK_DOS_PUNTOS);
    esperar(parser, TOK_NEWLINE);
    return parsear_cuerpo(parser, dos_puntos.linea);
}

static void esperar_end(EstadoParser* parser)
{
    esperar(parser, TOK_END);
    esperar_fin_linea(parser);
}

static Nodo* parsear_bloque(EstadoParser* parser)
{
    Nodo* bloque = parsear_dos_puntos_cuerpo(parser);
    esperar_end(parser);
    return bloque;
}

static Nodo* parsear_parametro(EstadoParser* parser)
{
    Nodo* parametro = ast_nuevo_nodo(NODO_PARAMETRO, mirar(parser, 0).linea);

    if (es(parser, TOK_POR))
    {
        avanzar(parser);
        parametro->parametro.modificable = true;
    }

    parametro->parametro.tipo = parsear_tipo(parser, true);

    Token tok_nombre = esperar(parser, TOK_IDENTIFIER);
    parametro->parametro.nombre = ast_copiar_texto(tok_nombre.inicio, tok_nombre.longitud);

    return parametro;
}

static Nodo* parsear_funcion(EstadoParser* parser)
{
    Nodo* funcion = ast_nuevo_nodo(NODO_FUNCION, mirar(parser, 0).linea);
    if (es(parser, TOK_VOID))
    {
        avanzar(parser);
        funcion->funcion.tipo_retorno.base = TIPO_VOID;
    }
    else
    {
        funcion->funcion.tipo_retorno = parsear_tipo(parser, true);
    }

    Token tok_nombre = esperar(parser, TOK_IDENTIFIER);
    funcion->funcion.nombre = ast_copiar_texto(tok_nombre.inicio, tok_nombre.longitud);

    esperar(parser, TOK_OPEN_PARENTHESIS);
    if (!es(parser, TOK_CLOSE_PARENTHESIS))
    {
        lista_agregar(&funcion->funcion.parametros, parsear_parametro(parser));
        while (es(parser, TOK_COMA))
        {
            avanzar(parser);
            lista_agregar(&funcion->funcion.parametros, parsear_parametro(parser));
        }
    }
    esperar(parser, TOK_CLOSE_PARENTHESIS);

    funcion->funcion.cuerpo = parsear_bloque(parser);
    return funcion;
}

// SENTENCIAS

// Cada elsif es un if dentro del si_no del anterior
static Nodo* parsear_rama_if(EstadoParser* parser)
{
    Token tok_if = avanzar(parser);
    Nodo* n = ast_nuevo_nodo(NODO_IF, tok_if.linea);

    n->if_.condicion = parsear_expresion(parser);
    n->if_.entonces  = parsear_dos_puntos_cuerpo(parser);

    if (es(parser, TOK_ELSIF))
    {
        n->if_.si_no = parsear_rama_if(parser);
    }
    else if (es(parser, TOK_ELSE))
    {
        avanzar(parser);
        n->if_.si_no = parsear_dos_puntos_cuerpo(parser);
    }
    return n;
}

static Nodo* parsear_if(EstadoParser* parser)
{
    Nodo* n = parsear_rama_if(parser);
    esperar_end(parser);
    return n;
}

static Nodo* parsear_while(EstadoParser* parser)
{
    Token tok_while = esperar(parser, TOK_WHILE);
    Nodo* n = ast_nuevo_nodo(NODO_WHILE, tok_while.linea);

    n->while_.condicion = parsear_expresion(parser);
    n->while_.cuerpo    = parsear_bloque(parser);
    return n;
}

static Nodo* parsear_for(EstadoParser* parser)
{
    Token tok_for = esperar(parser, TOK_FOR);
    Nodo* n = ast_nuevo_nodo(NODO_FOR, tok_for.linea);

    if (es_tipo_variable(parser) && !es(parser, TOK_STRUCT))
        n->for_.tipo = tipo_de_token(avanzar(parser).tipo);

    Token tok_nombre = esperar(parser, TOK_IDENTIFIER);
    n->for_.nombre = ast_copiar_texto(tok_nombre.inicio, tok_nombre.longitud);

    esperar(parser, TOK_FROM);
    n->for_.desde = parsear_expresion(parser);
    esperar(parser, TOK_TO);
    n->for_.hasta = parsear_expresion(parser);

    n->for_.cuerpo = parsear_bloque(parser);
    return n;
}

static Nodo* parsear_ret(EstadoParser* parser)
{
    Token tok_ret = esperar(parser, TOK_RET);
    Nodo* n = ast_nuevo_nodo(NODO_RET, tok_ret.linea);

    if (!es(parser, TOK_NEWLINE) && !es(parser, TOK_EOF))
        n->ret.valor = parsear_expresion(parser);

    esperar_fin_linea(parser);
    return n;
}

static Nodo* parsear_salto(EstadoParser* parser, ClaseNodo clase)
{
    Token t = avanzar(parser);
    esperar_fin_linea(parser);
    return ast_nuevo_nodo(clase, t.linea);
}

static Nodo* parsear_asignacion(EstadoParser* parser, Nodo* lugar, Operador operador)
{
    Nodo* n = ast_nuevo_nodo(NODO_ASIGNACION, lugar->linea);
    n->asignacion.lugar    = lugar;
    n->asignacion.operador = operador;

    avanzar(parser);
    n->asignacion.valor = parsear_expresion(parser);

    esperar_fin_linea(parser);
    return n;
}

static Nodo* parsear_incremento(EstadoParser* parser, Nodo* lugar, Operador operador)
{
    Nodo* n = ast_nuevo_nodo(NODO_INCREMENTO, lugar->linea);
    n->incremento.lugar    = lugar;
    n->incremento.operador = operador;

    avanzar(parser);
    esperar_fin_linea(parser);
    return n;
}

static Nodo* parsear_sentencia_nombre(EstadoParser* parser)
{
    if (mirar(parser, 1).tipo == TOK_OPEN_PARENTHESIS)
    {
        Nodo* llamada = parsear_llamada(parser);
        esperar_fin_linea(parser);
        return llamada;
    }

    Nodo* lugar = parsear_sufijos(parser, nueva_variable(avanzar(parser)));

    switch (mirar(parser, 0).tipo)
    {
    case TOK_IGUAL:         return parsear_asignacion(parser, lugar, OP_ASIGNAR);
    case TOK_MAS_IGUAL:     return parsear_asignacion(parser, lugar, OP_SUMAR_ASIGNAR);
    case TOK_MENOS_IGUAL:   return parsear_asignacion(parser, lugar, OP_RESTAR_ASIGNAR);
    case TOK_POR_IGUAL:     return parsear_asignacion(parser, lugar, OP_MUL_ASIGNAR);
    case TOK_ENTRE_IGUAL:   return parsear_asignacion(parser, lugar, OP_DIV_ASIGNAR);

    case TOK_MAS_MAS:       return parsear_incremento(parser, lugar, OP_INCREMENTO);
    case TOK_MENOS_MENOS:   return parsear_incremento(parser, lugar, OP_DECREMENTO);

    default:                error_se_esperaba(parser, "una asignacion o una llamada");
    }
}

static Nodo* parsear_sentencia(EstadoParser* parser)
{
    int tipo_decl = -1;
    if (es_declaracion(parser, &tipo_decl))
        return parsear_declaracion_variable(parser, tipo_decl);

    switch (mirar(parser, 0).tipo)
    {
    case TOK_IF:         return parsear_if(parser);
    case TOK_WHILE:      return parsear_while(parser);
    case TOK_FOR:        return parsear_for(parser);
    case TOK_RET:        return parsear_ret(parser);
    case TOK_BREAK:      return parsear_salto(parser, NODO_BREAK);
    case TOK_CONTINUE:   return parsear_salto(parser, NODO_CONTINUE);
    case TOK_IDENTIFIER: return parsear_sentencia_nombre(parser);
    default:             error_se_esperaba(parser, "una sentencia");
    }
}

// PROGRAMA

static Nodo* parsear_struct(EstadoParser* parser)
{
    Token tok_struct = esperar(parser, TOK_STRUCT);
    Nodo* n = ast_nuevo_nodo(NODO_STRUCT, tok_struct.linea);
    Token tok_nombre = esperar(parser, TOK_IDENTIFIER);
    n->struct_.nombre = ast_copiar_texto(tok_nombre.inicio, (size_t)tok_nombre.longitud);

    esperar(parser, TOK_DOS_PUNTOS);
    esperar(parser, TOK_NEWLINE);
    quitar_saltos_linea(parser);
    while (!es(parser, TOK_END) && !es(parser, TOK_EOF))
    {
        size_t pos_tipo = parser->pos;
        TipoDato tipo = parsear_tipo(parser, false);
        while (true)
        {
            Token nombre = esperar(parser, TOK_IDENTIFIER);
            Nodo* miembro = ast_nuevo_nodo(NODO_MIEMBRO, nombre.linea);
            miembro->miembro.nombre = ast_copiar_texto(nombre.inicio, (size_t)nombre.longitud);
            miembro->miembro.tipo = tipo;
            lista_agregar(&n->struct_.miembros, miembro);

            if (!es(parser, TOK_COMA))
                break;
            avanzar(parser);

            // Cada nodo necesita su propia copia del tipo
            size_t pos_nombre = parser->pos;
            parser->pos = pos_tipo;
            tipo = parsear_tipo(parser, false);
            parser->pos = pos_nombre;
        }
        esperar_fin_linea(parser);
        quitar_saltos_linea(parser);
    }
    esperar_end(parser);
    if (n->struct_.miembros.cantidad == 0)
        error_en(tok_struct.linea, "un struct tiene que tener al menos un campo");

    return n;
}

static void parsear_export(EstadoParser* parser, ListaNodos* exports)
{
    do
    {
        avanzar(parser);
        Token nombre = esperar(parser, TOK_IDENTIFIER);
        Nodo* n = ast_nuevo_nodo(NODO_EXPORT, nombre.linea);
        n->export.nombre = ast_copiar_texto(nombre.inicio, (size_t)nombre.longitud);
        lista_agregar(exports, n);
    } while (es(parser, TOK_COMA));

    esperar_fin_linea(parser);
    quitar_saltos_linea(parser);
    if (!es(parser, TOK_EOF))
        error_se_esperaba(parser, "el final del fichero (export va lo ultimo)");
}

static Nodo* parsear_programa(EstadoParser* parser)
{
    Nodo* programa = ast_nuevo_nodo(NODO_PROGRAMA, mirar(parser, 0).linea);
    quitar_saltos_linea(parser);

    while (es(parser, TOK_IMPORT))
    {
        lista_agregar(&programa->programa.imports, parsear_import(parser));
        quitar_saltos_linea(parser);
    }

    bool hay_funcion = false;
    while (!es(parser, TOK_EOF))
    {
        Nodo* declaracion = NULL;
        int tipo_decl = -1;

        if (es(parser, TOK_EXPORT))
        {
            parsear_export(parser, &programa->programa.exports);
            break;
        }

        TipoToken tras_nombre = mirar(parser, 2).tipo;
        if (es(parser, TOK_STRUCT) && (tras_nombre == TOK_DOS_PUNTOS || tras_nombre == TOK_OPEN_LLAVE ||
                                       tras_nombre == TOK_NEWLINE))
        {
            declaracion = parsear_struct(parser);
        }
        else if (es_declaracion(parser, &tipo_decl))
        {
            declaracion = parsear_declaracion_variable(parser, tipo_decl);
        }
        else if (es_tipo_variable(parser) || es(parser, TOK_VOID))
        {
            declaracion = parsear_funcion(parser);
            hay_funcion = true;
        }
        else
        {
            error_se_esperaba(parser, "una declaracion o una funcion");
        }

        lista_agregar(&programa->programa.declaraciones, declaracion);
        quitar_saltos_linea(parser);
    }

    // Un modulo puede tener solo structs
    if (!hay_funcion && programa->programa.exports.cantidad == 0)
        error_en(mirar(parser, 0).linea, "el programa necesita al menos una funcion");

    esperar(parser, TOK_EOF);
    return programa;
}

Nodo* parser_main(ListaTokens lista_tokens)
{
    EstadoParser parser;
    parser.lista_tokens = lista_tokens;
    parser.pos = 0;

    return parsear_programa(&parser);
}

Nodo* parser_expresion(const char* texto, size_t longitud, int linea)
{
    ListaTokens lista_tokens = lexer_texto(ast_copiar_texto(texto, longitud), linea, false);
    if (lista_tokens.tokens == NULL)
        exit(3);

    EstadoParser parser = { .lista_tokens = lista_tokens, .pos = 0 };
    Nodo* expresion = parsear_expresion(&parser);
    if (!es(&parser, TOK_EOF))
        error_se_esperaba(&parser, "el final de la expresion");

    free(lista_tokens.tokens);
    free(lista_tokens.fuente);
    return expresion;
}
