#ifndef AST_H
#define AST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// X(valor, texto)

#define LISTA_CLASES_NODO(X)            \
    X(NODO_PROGRAMA,   "PROGRAMA")      \
    X(NODO_IMPORT,     "IMPORT")        \
    X(NODO_FUNCION,    "FUNCION")       \
    X(NODO_PARAMETRO,  "PARAMETRO")     \
    X(NODO_BLOQUE,     "BLOQUE")        \
    X(NODO_DECL_VAR,   "DECL_VAR")      \
    X(NODO_ASIGNACION, "ASIGNACION")    \
    X(NODO_INCREMENTO, "INCREMENTO")    \
    X(NODO_IF,         "IF")            \
    X(NODO_WHILE,      "WHILE")         \
    X(NODO_FOR,        "FOR")           \
    X(NODO_RET,        "RET")           \
    X(NODO_BREAK,      "BREAK")         \
    X(NODO_CONTINUE,   "CONTINUE")      \
    X(NODO_LITERAL,    "LITERAL")       \
    X(NODO_VARIABLE,   "VARIABLE")      \
    X(NODO_LLAMADA,    "LLAMADA")       \
    X(NODO_UNARIO,     "UNARIO")        \
    X(NODO_BINARIO,    "BINARIO")       \
    X(NODO_INDICE,     "INDICE")        \
    X(NODO_LISTA,      "LISTA")         \
    X(NODO_CAMPO,      "CAMPO")         \
    X(NODO_STRUCT,     "STRUCT")        \
    X(NODO_MIEMBRO,    "MIEMBRO")       \
    X(NODO_EXPORT,     "EXPORT")

#define LISTA_TIPOS(X)                  \
    X(TIPO_NINGUNO, "?")                \
    X(TIPO_VOID,    "void")             \
    X(TIPO_U1,      "u1")               \
    X(TIPO_U2,      "u2")               \
    X(TIPO_U4,      "u4")               \
    X(TIPO_U8,      "u8")               \
    X(TIPO_U16,     "u16")              \
    X(TIPO_U32,     "u32")              \
    X(TIPO_U64,     "u64")              \
    X(TIPO_I2,      "i2")               \
    X(TIPO_I4,      "i4")               \
    X(TIPO_I8,      "i8")               \
    X(TIPO_I16,     "i16")              \
    X(TIPO_I32,     "i32")              \
    X(TIPO_I64,     "i64")              \
    X(TIPO_F16,     "f16")              \
    X(TIPO_F32,     "f32")              \
    X(TIPO_F64,     "f64")              \
    X(TIPO_BOOL,    "bool")             \
    X(TIPO_CHAR,    "char")             \
    X(TIPO_STR,     "str")              \
    X(TIPO_STRUCT,  "struct")

#define LISTA_OPERADORES(X)             \
    X(OP_SUMA,           "+")           \
    X(OP_RESTA,          "-")           \
    X(OP_MUL,            "*")           \
    X(OP_DIV,            "/")           \
    X(OP_RESTO,          "%")           \
    X(OP_POT,            "**")          \
    X(OP_IGUAL,          "==")          \
    X(OP_DISTINTO,       "!=")          \
    X(OP_MENOR,          "<")           \
    X(OP_MENOR_IGUAL,    "<=")          \
    X(OP_MAYOR,          ">")           \
    X(OP_MAYOR_IGUAL,    ">=")          \
    X(OP_Y,              "&&")          \
    X(OP_O,              "||")          \
    X(OP_NO,             "!")           \
    X(OP_AND_BITS,       "&")           \
    X(OP_OR_BITS,        "|")           \
    X(OP_XOR_BITS,       "^")           \
    X(OP_NOT_BITS,       "~")           \
    X(OP_SHL,            "<<")          \
    X(OP_SHR,            ">>")          \
    X(OP_NEGATIVO,       "-")           \
    X(OP_ASIGNAR,        "=")           \
    X(OP_SUMAR_ASIGNAR,  "+=")          \
    X(OP_RESTAR_ASIGNAR, "-=")          \
    X(OP_MUL_ASIGNAR,    "*=")          \
    X(OP_DIV_ASIGNAR,    "/=")          \
    X(OP_INCREMENTO,     "++")          \
    X(OP_DECREMENTO,     "--")

#define LISTA_CLASES_LITERAL(X)         \
    X(LIT_ENTERO,  "entero")            \
    X(LIT_DECIMAL, "decimal")           \
    X(LIT_CHAR,    "char")              \
    X(LIT_STR,     "str")               \
    X(LIT_BOOL,    "bool")              \
    X(LIT_INF,     "inf")

#define COMO_ENUM(valor, texto) valor,
typedef enum { LISTA_CLASES_NODO(COMO_ENUM)    } ClaseNodo;
typedef enum { LISTA_TIPOS(COMO_ENUM)          } Tipo;
typedef enum { LISTA_OPERADORES(COMO_ENUM)     } Operador;
typedef enum { LISTA_CLASES_LITERAL(COMO_ENUM) } ClaseLiteral;
#undef COMO_ENUM

struct Nodo;

typedef struct {
    struct Nodo **elementos;
    size_t        cantidad;
    size_t        capacidad;
} ListaNodos;

#define MAX_DIMENSIONES 8

// f32[2, 3]: cantidad 2. f32[,]: abierta
typedef struct {
    size_t cantidad;
    size_t tamano[MAX_DIMENSIONES];
    bool   abierta;
} Forma;

typedef enum { CONST_SIN_MIRAR, CONST_MIRANDO, CONST_CONOCIDA, CONST_DESCONOCIDA } EstadoConst;

typedef struct {
    Tipo         base;
    Forma        forma;
    char        *nombre;
    struct Nodo *definicion;     // lo pone el semantico
    struct Nodo *medidas;        // los tamanos de f32[N, 3], NULL si son numeros
} TipoDato;

typedef struct {
    ListaNodos imports;
    ListaNodos declaraciones;
    ListaNodos exports;
} DatosPrograma;

typedef struct {
    char *ruta;
} DatosImport;

typedef struct {
    char *nombre;
} DatosExport;

typedef struct {
    TipoDato     tipo_retorno;
    char        *nombre;
    ListaNodos   parametros;
    struct Nodo *cuerpo;

    // Para el semantico
    bool         redimensiona;
    bool         la_usa;
} DatosFuncion;

typedef struct {
    TipoDato  tipo;
    bool      modificable;
    bool      redimensiona;      // lo pone el semantico
    char     *nombre;
} DatosParametro;

typedef struct {
    char       *nombre;
    ListaNodos  miembros;
    int         estado;
} DatosStruct;

typedef struct {
    TipoDato  tipo;
    char     *nombre;
} DatosMiembro;

typedef struct {
    ListaNodos sentencias;
} DatosBloque;

typedef struct {
    TipoDato     tipo;
    char        *nombre;
    struct Nodo *valor;
    bool         constante;

    // Lo pone el semantico
    bool         global;
    EstadoConst  estado;
    bool         negativo;
    uint64_t     numero;         // sin signo
} DatosDeclVar;

// lugar: x, v[i] o p.x

typedef struct {
    struct Nodo *lugar;
    Operador     operador;
    struct Nodo *valor;
} DatosAsignacion;

typedef struct {
    struct Nodo *lugar;
    Operador     operador;
} DatosIncremento;

typedef struct {
    struct Nodo *condicion;
    struct Nodo *entonces;
    struct Nodo *si_no;          // elsif o else
} DatosIf;

typedef struct {
    struct Nodo *condicion;
    struct Nodo *cuerpo;
} DatosWhile;

typedef struct {
    Tipo         tipo;
    char        *nombre;
    struct Nodo *desde;
    struct Nodo *hasta;
    struct Nodo *cuerpo;
} DatosFor;

typedef struct {
    struct Nodo *valor;
} DatosRet;

typedef struct {
    ClaseLiteral clase;
    union {
        uint64_t  entero;
        char     *texto;
        uint32_t  codigo;
        bool      booleano;
    };
} DatosLiteral;

typedef struct {
    char        *nombre;
    struct Nodo *declaracion;
} DatosVariable;

typedef struct {
    char       *nombre;
    ListaNodos  argumentos;
    struct Nodo *funcion;        // NULL en out, len...
} DatosLlamada;

typedef struct {
    Operador     operador;
    struct Nodo *operando;
} DatosUnario;

typedef struct {
    Operador     operador;
    struct Nodo *izquierda;
    struct Nodo *derecha;
} DatosBinario;

typedef struct {
    struct Nodo *array;
    ListaNodos   indices;
} DatosIndice;

typedef struct {
    ListaNodos elementos;
    bool       llaves;
} DatosLista;

typedef struct {
    struct Nodo *objeto;
    char        *nombre;
} DatosCampo;

typedef struct Nodo {
    ClaseNodo clase;
    int       linea;

    // Lo pone el semantico
    TipoDato  tipo;
    int       modulo;

    union {
        DatosPrograma   programa;
        DatosImport     import;
        DatosFuncion    funcion;
        DatosParametro  parametro;
        DatosBloque     bloque;
        DatosDeclVar    decl_var;
        DatosAsignacion asignacion;
        DatosIncremento incremento;
        DatosIf         if_;
        DatosWhile      while_;
        DatosFor        for_;
        DatosRet        ret;
        DatosLiteral    literal;
        DatosVariable   variable;
        DatosLlamada    llamada;
        DatosUnario     unario;
        DatosBinario    binario;
        DatosIndice     indice;
        DatosLista      lista;
        DatosCampo      campo;
        DatosStruct     struct_;
        DatosMiembro    miembro;
        DatosExport     export;
    };
} Nodo;

Nodo *ast_nuevo_nodo(ClaseNodo clase, int linea);

void lista_agregar(ListaNodos *lista, Nodo *nodo);

char *ast_copiar_texto(const char *texto, size_t longitud);

void ast_liberar(Nodo *nodo);

void ast_imprimir(const Nodo *nodo);

const char *nombre_clase_nodo(ClaseNodo clase);
const char *nombre_tipo(Tipo tipo);
const char *simbolo_operador(Operador operador);
const char *nombre_clase_literal(ClaseLiteral clase);

#endif
