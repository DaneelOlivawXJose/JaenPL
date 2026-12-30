#include <inttypes.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "generador.h"
#include "../errores/errores.h"
#include "../semantico/tipos.h"

typedef struct {
    const Nodo *llamada;
    int         numero;
} Temporal;

typedef struct {
    FILE *salida;
    int   nivel;
    const Nodo *funcion;

    TipoDato *definidos;
    size_t    cantidad_definidos;

    Temporal *temporales;
    size_t    cantidad_temporales;
    int       siguiente_temporal;
} Generador;

static const char *const PRELUDIO =
    "// Generado por el compilador de Jaen. No lo edites a mano.\n"
    "#include <limits.h>\n"
    "#include <math.h>\n"
    "#include <stdbool.h>\n"
    "#include <stdint.h>\n"
    "#include <stdio.h>\n"
    "#include <stdlib.h>\n"
    "#include <string.h>\n"
    "\n"
    "static inline void jaen_out_bool(bool x)            { fputs(x ? \"true\" : \"false\", stdout); }\n"
    "static inline void jaen_out_char(char x)            { putchar(x); }\n"
    "static inline void jaen_out_str(const char *x)      { fputs(x, stdout); }\n"
    "static inline void jaen_out_i(long long x)          { printf(\"%lld\", x); }\n"
    "static inline void jaen_out_u(unsigned long long x) { printf(\"%llu\", x); }\n"
    "static inline void jaen_out_f(double x)             { printf(\"%g\", x); }\n"
    "#define jaen_out_texto(t) fwrite(t, 1, sizeof(t) - 1, stdout)\n"
    "#define jaen_out(x) _Generic((x),                                          \\\n"
    "    bool: jaen_out_bool, char: jaen_out_char,                              \\\n"
    "    char *: jaen_out_str, const char *: jaen_out_str,                      \\\n"
    "    signed char: jaen_out_i, short: jaen_out_i, int: jaen_out_i,           \\\n"
    "    long: jaen_out_i, long long: jaen_out_i,                               \\\n"
    "    unsigned char: jaen_out_u, unsigned short: jaen_out_u,                 \\\n"
    "    unsigned int: jaen_out_u, unsigned long: jaen_out_u,                   \\\n"
    "    unsigned long long: jaen_out_u,                                        \\\n"
    "    float: jaen_out_f, double: jaen_out_f)(x)\n"
    "\n"
    "#define jaen_max(T) _Generic((T)0,                                         \\\n"
    "    signed char: (signed char)SCHAR_MAX, short: (short)SHRT_MAX,           \\\n"
    "    int: INT_MAX, long: LONG_MAX, long long: LLONG_MAX,                    \\\n"
    "    unsigned char: (unsigned char)UCHAR_MAX,                               \\\n"
    "    unsigned short: (unsigned short)USHRT_MAX, unsigned int: UINT_MAX,     \\\n"
    "    unsigned long: ULONG_MAX, unsigned long long: ULLONG_MAX,              \\\n"
    "    float: INFINITY, double: (double)INFINITY)\n"
    "#define jaen_min(T) _Generic((T)0,                                         \\\n"
    "    signed char: (signed char)SCHAR_MIN, short: (short)SHRT_MIN,           \\\n"
    "    int: INT_MIN, long: LONG_MIN, long long: LLONG_MIN,                    \\\n"
    "    unsigned char: (unsigned char)0, unsigned short: (unsigned short)0,    \\\n"
    "    unsigned int: 0u, unsigned long: 0ul, unsigned long long: 0ull,        \\\n"
    "    float: -INFINITY, double: -(double)INFINITY)\n"
    "\n"
    "#ifdef JAEN_SIN_COMPROBAR\n"
    "#define jaen_indice(i, tamano, linea) ((int64_t)(i))\n"
    "#else\n"
    "static inline int64_t jaen_indice(int64_t i, int64_t tamano, const char *linea)\n"
    "{\n"
    "    if (i < 0 || i >= tamano) {\n"
    "        fflush(stdout);\n"
    "        fprintf(stderr, \"ERROR linea %s: el indice %lld se sale del array, que va de 0 a %lld\\n\",\n"
    "                linea, (long long)i, (long long)tamano - 1);\n"
    "        exit(1);\n"
    "    }\n"
    "    return i;\n"
    "}\n"
    "#endif\n"
    "\n"
    "#ifdef JAEN_SIN_COMPROBAR\n"
    "#define jaen_letra(s, i, linea) ((s)[i])\n"
    "#else\n"
    "static inline char jaen_letra(const char *s, int64_t i, const char *linea)\n"
    "{\n"
    "    int64_t largo = (int64_t)strlen(s);\n"
    "    if (i < 0 || i >= largo) {\n"
    "        fflush(stdout);\n"
    "        fprintf(stderr, \"ERROR linea %s: el indice %lld se sale del texto, que tiene %lld letras\\n\",\n"
    "                linea, (long long)i, (long long)largo);\n"
    "        exit(1);\n"
    "    }\n"
    "    return s[i];\n"
    "}\n"
    "#endif\n"
    "\n"
    "static inline uint64_t jaen_pot_u(uint64_t base, int64_t exponente, const char *linea)\n"
    "{\n"
    "    if (exponente < 0 && base != 1) {\n"
    "        fflush(stdout);\n"
    "        fprintf(stderr, \"ERROR linea %s: un entero no se puede elevar a %lld: pasa la base a decimal, con a_f64\\n\", linea, (long long)exponente);\n"
    "        exit(1);\n"
    "    }\n"
    "    uint64_t r = 1;\n"
    "    for (; exponente > 0; exponente /= 2, base *= base)\n"
    "        if (exponente % 2 == 1)\n"
    "            r *= base;\n"
    "    return r;\n"
    "}\n"
    "static inline int64_t jaen_pot_i(int64_t base, int64_t exponente, const char *linea)\n"
    "{\n"
    "    if (exponente < 0 && base == -1)\n"
    "        return exponente % 2 == 0 ? 1 : -1;\n"
    "    return (int64_t)jaen_pot_u((uint64_t)base, exponente, linea);\n"
    "}\n"
    "\n"
    "static inline void jaen_rellenar(char *e, size_t cuantos, const void *inicial, size_t bytes, bool cero)\n"
    "{\n"
    "    if (cuantos > 0 && cero)\n"
    "        memset(e, 0, cuantos * bytes);\n"
    "    for (size_t i = 0; !cero && i < cuantos; i++)\n"
    "        memcpy(e + i * bytes, inicial, bytes);\n"
    "}\n"
    "static inline void *jaen_redim(void *e, int32_t *n, int d, const int64_t *nuevos,\n"
    "                               const void *inicial, size_t bytes, const char *linea)\n"
    "{\n"
    "    size_t total = 1, antes = 1;\n"
    "    bool cabe = true, filas_iguales = true, cero = true;\n"
    "    for (int i = 0; i < d; i++) {\n"
    "        if (nuevos[i] < 0 || nuevos[i] > INT32_MAX) {\n"
    "            fflush(stdout);\n"
    "            fprintf(stderr, \"ERROR linea %s: un array no puede medir %lld\\n\", linea, (long long)nuevos[i]);\n"
    "            exit(1);\n"
    "        }\n"
    "        antes *= (size_t)n[i];\n"
    "        cabe = cabe && !__builtin_mul_overflow(total, (size_t)nuevos[i], &total);\n"
    "        filas_iguales = filas_iguales && (i == 0 || nuevos[i] == n[i]);\n"
    "    }\n"
    "    for (size_t i = 0; i < bytes; i++)\n"
    "        cero = cero && ((const char *)inicial)[i] == 0;\n"
    "\n"
    "    size_t memoria;\n"
    "    cabe = cabe && !__builtin_mul_overflow(total, bytes, &memoria) && memoria <= PTRDIFF_MAX;\n"
    "    char *nuevo = NULL;\n"
    "    if (cabe && total == 0)\n"
    "        free(e);\n"
    "    else if (cabe)\n"
    "        nuevo = filas_iguales ? realloc(e, memoria) : malloc(memoria);\n"
    "    if (!cabe || (total > 0 && nuevo == NULL)) {\n"
    "        fflush(stdout);\n"
    "        fprintf(stderr, \"ERROR linea %s: no hay memoria para un array tan grande\\n\", linea);\n"
    "        exit(1);\n"
    "    }\n"
    "\n"
    "    if (total > 0 && filas_iguales) {\n"
    "        if (total > antes)\n"
    "            jaen_rellenar(nuevo + antes * bytes, total - antes, inicial, bytes, cero);\n"
    "    } else if (total > 0) {\n"
    "        size_t largo = (size_t)nuevos[d - 1], viejo = (size_t)n[d - 1];\n"
    "        size_t comun = largo < viejo ? largo : viejo;\n"
    "        int64_t i[8] = {0};\n"
    "        for (size_t f = 0; f < total / largo; f++) {\n"
    "            size_t fila = 0, copiar = antes > 0 ? comun : 0;\n"
    "            for (int k = 0; k < d - 1; k++) {\n"
    "                fila = fila * (size_t)n[k] + (size_t)i[k];\n"
    "                if (i[k] >= n[k])\n"
    "                    copiar = 0;\n"
    "            }\n"
    "            char *destino = nuevo + f * largo * bytes;\n"
    "            if (copiar > 0)\n"
    "                memcpy(destino, (const char *)e + fila * viejo * bytes, copiar * bytes);\n"
    "            jaen_rellenar(destino + copiar * bytes, largo - copiar, inicial, bytes, cero);\n"
    "            for (int k = d - 2; k >= 0 && ++i[k] == nuevos[k]; k--)\n"
    "                i[k] = 0;\n"
    "        }\n"
    "        free(e);\n"
    "    }\n"
    "    for (int i = 0; i < d; i++)\n"
    "        n[i] = (int32_t)nuevos[i];\n"
    "    return nuevo;\n"
    "}\n"
    "static inline void jaen_copiar(void *v, const void *otro, int d, size_t bytes, const char *linea)\n"
    "{\n"
    "    void *e, *datos;\n"
    "    int32_t n[8];\n"
    "    memcpy(&e, v, sizeof e);\n"
    "    memcpy(&datos, otro, sizeof datos);\n"
    "    if (e == datos && e != NULL)\n"
    "        return;\n"
    "    memcpy(n, (const char *)otro + sizeof datos, (size_t)d * sizeof *n);\n"
    "    for (int i = 0; i < d; i++)\n"
    "        bytes *= (size_t)n[i];\n"
    "    void *nuevo = NULL;\n"
    "    if (bytes == 0)\n"
    "        free(e);\n"
    "    else if ((nuevo = realloc(e, bytes)) == NULL) {\n"
    "        fflush(stdout);\n"
    "        fprintf(stderr, \"ERROR linea %s: no hay memoria para un array tan grande\\n\", linea);\n"
    "        exit(1);\n"
    "    }\n"
    "    else\n"
    "        memcpy(nuevo, datos, bytes);\n"
    "    memcpy(v, &nuevo, sizeof nuevo);\n"
    "    memcpy((char *)v + sizeof nuevo, n, (size_t)d * sizeof *n);\n"
    "}\n"
    "static inline void jaen_soltar(void *vista)\n"
    "{\n"
    "    void *e;\n"
    "    memcpy(&e, vista, sizeof e);\n"
    "    free(e);\n"
    "}\n"
    "static const char *jaen_texto(const char *e, int64_t largo)\n"
    "{\n"
    "    typedef struct Texto { struct Texto *otro; size_t hash; char t[]; } Texto;\n"
    "    static Texto **tabla;\n"
    "    static size_t huecos, cuantos;\n"
    "\n"
    "    const char *cero = largo > 0 ? memchr(e, 0, (size_t)largo) : NULL;\n"
    "    size_t bytes = cero != NULL ? (size_t)(cero - e) : largo > 0 ? (size_t)largo : 0;\n"
    "    if (bytes == 0)\n"
    "        return \"\";\n"
    "    size_t hash = 2166136261u;\n"
    "    for (size_t i = 0; i < bytes; i++)\n"
    "        hash = (hash ^ (unsigned char)e[i]) * 16777619u;\n"
    "    for (Texto *x = huecos > 0 ? tabla[hash % huecos] : NULL; x != NULL; x = x->otro)\n"
    "        if (x->hash == hash && strncmp(x->t, e, bytes) == 0 && x->t[bytes] == 0)\n"
    "            return x->t;\n"
    "\n"
    "    size_t nuevos = cuantos < huecos ? huecos : huecos == 0 ? 64 : huecos * 2;\n"
    "    Texto **nueva = nuevos == huecos ? tabla : calloc(nuevos, sizeof *nueva);\n"
    "    Texto *x = malloc(sizeof *x + bytes + 1);\n"
    "    if (nueva == NULL || x == NULL) {\n"
    "        fflush(stdout);\n"
    "        fprintf(stderr, \"ERROR: no hay memoria para mas textos\\n\");\n"
    "        exit(1);\n"
    "    }\n"
    "    for (size_t i = 0; nueva != tabla && i < huecos; i++)\n"
    "        for (Texto *y = tabla[i], *otro; y != NULL; y = otro) {\n"
    "            otro = y->otro;\n"
    "            y->otro = nueva[y->hash % nuevos];\n"
    "            nueva[y->hash % nuevos] = y;\n"
    "        }\n"
    "    if (nueva != tabla)\n"
    "        free(tabla);\n"
    "    tabla = nueva;\n"
    "    huecos = nuevos;\n"
    "    cuantos++;\n"
    "    memcpy(x->t, e, bytes);\n"
    "    x->t[bytes] = 0;\n"
    "    x->hash = hash;\n"
    "    x->otro = tabla[hash % huecos];\n"
    "    tabla[hash % huecos] = x;\n"
    "    return x->t;\n"
    "}\n";

// AYUDAS

static void *crecer(void *bloque, size_t bytes)
{
    void *nuevo = realloc(bloque, bytes);
    if (nuevo == NULL)
    {
        fprintf(stderr, "No queda memoria en el generador\n");
        exit(EXIT_FAILURE);
    }
    return nuevo;
}

static void escribir(Generador *g, const char *formato, ...)
{
    va_list args;
    va_start(args, formato);
    vfprintf(g->salida, formato, args);
    va_end(args);
}

static void sangria(Generador *g)
{
    escribir(g, "%*s", g->nivel * 4, "");
}

static void escribir_nombre(Generador *g, char letra, int modulo, const char *nombre)
{
    if (modulo == 0)
        escribir(g, "%c_%s", letra, nombre);
    else
        escribir(g, "%c%d_%s", letra, modulo, nombre);
}

static bool es_main(const Nodo *funcion)
{
    return funcion->modulo == 0 && strcmp(funcion->funcion.nombre, "main") == 0;
}

// TIPOS

static const char *tipo_base_c(Tipo tipo, int linea)
{
    switch (tipo)
    {
    case TIPO_VOID: return "void";
    case TIPO_U8:   return "uint8_t";
    case TIPO_U16:  return "uint16_t";
    case TIPO_U32:  return "uint32_t";
    case TIPO_U64:  return "uint64_t";
    case TIPO_I8:   return "int8_t";
    case TIPO_I16:  return "int16_t";
    case TIPO_I32:  return "int32_t";
    case TIPO_I64:  return "int64_t";
    case TIPO_F32:  return "float";
    case TIPO_F64:  return "double";
    case TIPO_BOOL: return "bool";
    case TIPO_CHAR: return "char";
    case TIPO_STR:  return "const char *";

    // C no los tiene
    case TIPO_U1:
    case TIPO_U2:
    case TIPO_U4:
    case TIPO_I2:
    case TIPO_I4:
    case TIPO_F16:
    case TIPO_STRUCT:
    case TIPO_NINGUNO:
        break;
    }
    error_linea(linea, "el tipo %s todavia no se puede generar", nombre_tipo(tipo));
}

// f32[2, 3] -> jaen_a2_3_f32, f32[,] -> jaen_vista2_f32
static void escribir_tipo(Generador *g, TipoDato tipo, int linea)
{
    bool compuesto = es_array(tipo);

    if (tipo.forma.abierta)
        escribir(g, "jaen_vista%zu_", tipo.forma.cantidad);
    else if (compuesto)
        escribir(g, "jaen_a");
    for (size_t i = 0; !tipo.forma.abierta && i < tipo.forma.cantidad; i++)
        escribir(g, "%zu_", tipo.forma.tamano[i]);

    if (tipo.base == TIPO_STRUCT)
        escribir_nombre(g, 's', tipo.definicion->modulo, tipo.definicion->struct_.nombre);
    else
        escribir(g, "%s", compuesto ? nombre_tipo(tipo.base) : tipo_base_c(tipo.base, linea));
}

static void escribir_valor_inicial(Generador *g, TipoDato tipo)
{
    if (tipo.forma.abierta)
    {
        escribir(g, "{0}");
    }
    else if (es_array(tipo))
    {
        escribir(g, "{{[0 ... %zu] = ", total_elementos(&tipo.forma) - 1);
        escribir_valor_inicial(g, tipo_elemento(tipo));
        escribir(g, "}}");
    }
    else if (tipo.base == TIPO_STRUCT)
    {
        const ListaNodos *miembros = &tipo.definicion->struct_.miembros;
        for (size_t i = 0; i < miembros->cantidad; i++)
        {
            escribir(g, i == 0 ? "{" : ", ");
            escribir_valor_inicial(g, miembros->elementos[i]->miembro.tipo);
        }
        escribir(g, "}");
    }
    else
    {
        escribir(g, tipo.base == TIPO_STR ? "\"\"" : "0");
    }
}

// Los arrays van en un struct para poder copiarlos y devolverlos
static void definir_tipo(Generador *g, TipoDato tipo, int linea)
{
    if (!es_array(tipo) && tipo.base != TIPO_STRUCT)
        return;
    for (size_t i = 0; i < g->cantidad_definidos; i++)
        if (mismo_tipo(g->definidos[i], tipo))
            return;

    if (es_array(tipo))
        definir_tipo(g, tipo_elemento(tipo), linea);
    else
        for (size_t i = 0; i < tipo.definicion->struct_.miembros.cantidad; i++)
        {
            const Nodo *miembro = tipo.definicion->struct_.miembros.elementos[i];
            definir_tipo(g, miembro->miembro.tipo, miembro->linea);
        }

    g->definidos = crecer(g->definidos, (g->cantidad_definidos + 1) * sizeof *g->definidos);
    g->definidos[g->cantidad_definidos++] = tipo;

    escribir(g, "typedef struct { ");
    if (es_array(tipo))
    {
        escribir_tipo(g, tipo_elemento(tipo), linea);
        if (tipo.forma.abierta)
            escribir(g, " *e; int32_t n[%zu]; ", tipo.forma.cantidad);
        else
            escribir(g, " e[%zu]; ", total_elementos(&tipo.forma));
    }
    else
    {
        for (size_t i = 0; i < tipo.definicion->struct_.miembros.cantidad; i++)
        {
            const Nodo *miembro = tipo.definicion->struct_.miembros.elementos[i];
            escribir_tipo(g, miembro->miembro.tipo, miembro->linea);
            escribir(g, " c_%s; ", miembro->miembro.nombre);
        }
    }
    escribir(g, "} ");
    escribir_tipo(g, tipo, linea);
    escribir(g, ";\n");
}

static void definir_tipos(Generador *g, const Nodo *n)
{
    const ListaNodos *lista = NULL;

    if (n == NULL)
        return;
    switch (n->clase)
    {
    case NODO_PROGRAMA:
        lista = &n->programa.declaraciones;
        break;
    case NODO_STRUCT:
        definir_tipo(g, (TipoDato){ .base = TIPO_STRUCT, .nombre = n->struct_.nombre, .definicion = (Nodo *)n }, n->linea);
        break;
    case NODO_FUNCION:
        definir_tipo(g, n->funcion.tipo_retorno, n->linea);
        definir_tipos(g, n->funcion.cuerpo);
        lista = &n->funcion.parametros;
        break;
    case NODO_PARAMETRO:
    case NODO_DECL_VAR:
        definir_tipo(g, n->tipo, n->linea);
        break;
    case NODO_BLOQUE:
        lista = &n->bloque.sentencias;
        break;
    case NODO_IF:
        definir_tipos(g, n->if_.entonces);
        definir_tipos(g, n->if_.si_no);
        break;
    case NODO_WHILE:
        definir_tipos(g, n->while_.cuerpo);
        break;
    case NODO_FOR:
        definir_tipos(g, n->for_.cuerpo);
        break;
    default:
        break;
    }

    for (size_t i = 0; lista != NULL && i < lista->cantidad; i++)
        definir_tipos(g, lista->elementos[i]);
}

// LUGARES

static void generar_expresion(Generador *g, const Nodo *n);

// Los arrays y structs van por puntero para no copiarlos
static bool es_puntero(const Nodo *parametro)
{
    TipoDato tipo = parametro->parametro.tipo;
    if (tipo.forma.abierta)
        return parametro->parametro.redimensiona;
    return (parametro->parametro.modificable || es_array(tipo) || es_struct(tipo));
}

// Las const conocidas se cambian por su valor
static bool es_const_conocida(const Nodo *n)
{
    return n->clase == NODO_DECL_VAR && n->decl_var.estado == CONST_CONOCIDA;
}

static void generar_variable(Generador *g, const Nodo *n)
{
    const Nodo *declaracion = n->variable.declaracion;
    if (es_const_conocida(declaracion))
    {
        const DatosDeclVar *d = &declaracion->decl_var;
        escribir(g, "((%s)%" PRIu64 "ULL)", tipo_base_c(declaracion->tipo.base, n->linea),
                 d->negativo ? -d->numero : d->numero);
        return;
    }

    bool puntero = declaracion->clase == NODO_PARAMETRO && es_puntero(declaracion);
    bool global = declaracion->clase == NODO_DECL_VAR && declaracion->decl_var.global;

    escribir(g, puntero ? "(*" : "");
    escribir_nombre(g, 'v', global ? declaracion->modulo : 0, n->variable.nombre);
    escribir(g, puntero ? ")" : "");
}

static void generar_dimension(Generador *g, const Nodo *array, size_t d)
{
    if (array->tipo.forma.abierta)
    {
        generar_expresion(g, array);
        escribir(g, ".n[%zu]", d);
    }
    else
    {
        escribir(g, "%zu", array->tipo.forma.tamano[d]);
    }
}

static void escribir_linea(Generador *g, int linea)
{
    const char *fichero = errores_fichero_actual();
    if (fichero == NULL)
        escribir(g, "\"%d\"", linea);
    else
        escribir(g, "\"%d de %s\"", linea, fichero);
}

// TEMPORALES

// suma(crear(3)): lo de crear va a un temporal que se libera solo
#define SOLTAR " __attribute__((cleanup(jaen_soltar)))"

static bool es_llamada_abierta(const Nodo *n)
{
    return n->clase == NODO_LLAMADA && n->tipo.forma.abierta;
}

static bool abrir_temporales(Generador *g, Nodo *const *nodos, size_t cantidad)
{
    bool abierto = false;
    for (size_t i = 0; i < cantidad; i++)
    {
        const Nodo *n = nodos[i];
        if (!es_llamada_abierta(n))
            continue;
        int numero = g->siguiente_temporal++;
        escribir(g, abierto ? "" : "({ ");
        escribir_tipo(g, n->tipo, n->linea);
        escribir(g, " jaen_t%d" SOLTAR " = ", numero);
        generar_expresion(g, n);
        escribir(g, "; ");
        g->temporales = crecer(g->temporales, (g->cantidad_temporales + 1) * sizeof *g->temporales);
        g->temporales[g->cantidad_temporales++] = (Temporal){ n, numero };
        abierto = true;
    }
    return abierto;
}

static bool generar_temporal(Generador *g, const Nodo *n)
{
    for (size_t i = g->cantidad_temporales; i > 0; i--)
    {
        if (g->temporales[i - 1].llamada == n)
        {
            escribir(g, "jaen_t%d", g->temporales[i - 1].numero);
            return true;
        }
    }
    return false;
}

static void generar_indice(Generador *g, const Nodo *n, size_t d)
{
    escribir(g, "jaen_indice(");
    generar_expresion(g, n->indice.indices.elementos[d]);
    escribir(g, ", ");
    generar_dimension(g, n->indice.array, d);
    escribir(g, ", ");
    escribir_linea(g, n->linea);
    escribir(g, ")");
}

// m[i, j] -> e[i * columnas + j]
static void generar_elemento(Generador *g, const Nodo *n)
{
    if (!es_array(n->indice.array->tipo))
    {
        escribir(g, "jaen_letra(");
        generar_expresion(g, n->indice.array);
        escribir(g, ", ");
        generar_expresion(g, n->indice.indices.elementos[0]);
        escribir(g, ", ");
        escribir_linea(g, n->linea);
        escribir(g, ")");
        return;
    }

    size_t dimensiones = n->indice.indices.cantidad;
    bool temporal = abrir_temporales(g, &n->indice.array, 1);

    generar_expresion(g, n->indice.array);
    escribir(g, ".e[");
    for (size_t d = 1; d < dimensiones; d++)
        escribir(g, "(");
    generar_indice(g, n, 0);
    for (size_t d = 1; d < dimensiones; d++)
    {
        escribir(g, " * ");
        generar_dimension(g, n->indice.array, d);
        escribir(g, " + ");
        generar_indice(g, n, d);
        escribir(g, ")");
    }
    escribir(g, temporal ? "]; })" : "]");
}

// EXPRESIONES

// \0 se escribe \000, para que no se junte con lo de detras
static void generar_texto(Generador *g, const char *texto, int linea)
{
    escribir(g, "\"");
    for (const char *p = texto; *p != '\0'; p++)
    {
        if (*p != '\\')
        {
            escribir(g, "%c", *p);
            continue;
        }

        p++;
        if (*p == '0')
            escribir(g, "\\000");
        else if (strchr("ntr\\'\"", *p) != NULL)
            escribir(g, "\\%c", *p);
        else
            error_linea(linea, "secuencia de escape desconocida");
    }
    escribir(g, "\"");
}

static void generar_literal(Generador *g, const Nodo *n)
{
    switch (n->literal.clase)
    {
    case LIT_ENTERO:
        escribir(g, "%" PRIu64 "%s", n->literal.entero, n->literal.entero > INT64_MAX ? "ULL" : "");
        break;
    case LIT_DECIMAL:
        escribir(g, "%s", n->literal.texto);
        break;
    case LIT_CHAR:
        if (n->literal.codigo > 127)
            error_linea(n->linea, "un char solo puede ser ASCII, de momento");
        // En C 'a' es un int
        escribir(g, "((char)%" PRIu32 ")", n->literal.codigo);
        break;
    case LIT_STR:
        generar_texto(g, n->literal.texto, n->linea);
        break;
    case LIT_BOOL:
        escribir(g, "((bool)%d)", n->literal.booleano ? 1 : 0);
        break;
    case LIT_INF:
        escribir(g, "jaen_max(%s)", tipo_base_c(n->tipo.base, n->linea));
        break;
    }
}

static void generar_elementos(Generador *g, const Nodo *n)
{
    for (size_t i = 0; i < n->lista.elementos.cantidad; i++)
    {
        const Nodo *elemento = n->lista.elementos.elementos[i];
        if (i > 0)
            escribir(g, ", ");
        if (!n->lista.llaves && n->tipo.forma.cantidad > 1)
            generar_elementos(g, elemento);
        else
            generar_expresion(g, elemento);
    }
}

static void generar_lista(Generador *g, const Nodo *n)
{
    escribir(g, "((");
    escribir_tipo(g, n->tipo, n->linea);
    escribir(g, n->lista.llaves ? "){" : "){{");
    generar_elementos(g, n);
    escribir(g, n->lista.llaves ? "})" : "}})");
}

// Puntero a los datos y tamanos, sin copiar
static void generar_vista(Generador *g, const Nodo *n, TipoDato vista)
{
    if (n->tipo.forma.abierta)
    {
        generar_expresion(g, n);
        return;
    }

    escribir(g, "(");
    escribir_tipo(g, vista, n->linea);
    escribir(g, "){(");
    escribir_tipo(g, tipo_elemento(vista), n->linea);
    if (n->clase == NODO_LISTA)
    {
        escribir(g, "[%zu]){", total_elementos(&n->tipo.forma));
        generar_elementos(g, n);
        escribir(g, "}");
    }
    else if (es_lugar(n))
    {
        escribir(g, " *)");
        generar_expresion(g, n);
        escribir(g, ".e");
    }
    else
    {
        escribir(g, " *)(");
        escribir_tipo(g, n->tipo, n->linea);
        escribir(g, "[1]){");
        generar_expresion(g, n);
        escribir(g, "}[0].e");
    }
    for (size_t d = 0; d < n->tipo.forma.cantidad; d++)
        escribir(g, "%s%zu", d == 0 ? ", {" : ", ", n->tipo.forma.tamano[d]);
    escribir(g, "}}");
}

static void generar_argumento(Generador *g, const Nodo *n, const Nodo *parametro)
{
    TipoDato tipo = parametro->parametro.tipo;

    if (!es_puntero(parametro))
    {
        if (tipo.forma.abierta)
            generar_vista(g, n, tipo);
        else
            generar_expresion(g, n);
    }
    else if (es_lugar(n))
    {
        escribir(g, "&");
        generar_expresion(g, n);
    }
    else
    {
        escribir(g, "(");
        escribir_tipo(g, tipo, n->linea);
        escribir(g, "[1]){");
        generar_expresion(g, n);
        escribir(g, "}");
    }
}

static const TipoDato LETRAS = { .base = TIPO_CHAR, .forma = { .cantidad = 1, .abierta = true } };

// a_str guarda cada texto distinto una sola vez, y no lo libera hasta el final
static void generar_llamada(Generador *g, const Nodo *n)
{
    const ListaNodos *argumentos = &n->llamada.argumentos;
    const Nodo *f = n->llamada.funcion;

    if (es_llamada_abierta(n) && generar_temporal(g, n))
        return;
    bool temporal = abrir_temporales(g, argumentos->elementos, argumentos->cantidad);

    Tipo destino = f == NULL ? tipo_casteo(n->llamada.nombre) : TIPO_NINGUNO;
    if (destino != TIPO_NINGUNO)
    {
        escribir(g, "((%s)", tipo_base_c(destino, n->linea));
        generar_expresion(g, argumentos->elementos[0]);
        escribir(g, ")");
        return;
    }
    if (f == NULL && strcmp(n->llamada.nombre, "a_str") == 0)
    {
        escribir(g, "({ jaen_vista1_char jaen_v = ");
        generar_vista(g, argumentos->elementos[0], LETRAS);
        escribir(g, "; jaen_texto(jaen_v.e, jaen_v.n[0]); })%s", temporal ? "; })" : "");
        return;
    }
    if (f == NULL && !es_array(argumentos->elementos[0]->tipo))
    {
        escribir(g, "((int32_t)strlen(");
        generar_expresion(g, argumentos->elementos[0]);
        escribir(g, "))");
        return;
    }
    if (f == NULL)
    {
        size_t d = argumentos->cantidad == 2 ? (size_t)argumentos->elementos[1]->literal.entero : 0;
        generar_dimension(g, argumentos->elementos[0], d);
        escribir(g, temporal ? "; })" : "");
        return;
    }

    escribir_nombre(g, 'f', f->modulo, f->funcion.nombre);
    escribir(g, "(");
    for (size_t i = 0; i < argumentos->cantidad; i++)
    {
        if (i > 0)
            escribir(g, ", ");
        generar_argumento(g, argumentos->elementos[i], f->funcion.parametros.elementos[i]);
    }
    escribir(g, temporal ? "); })" : ")");
}

static void generar_unario(Generador *g, const Nodo *n)
{
    // -inf en un u8 es 0
    bool negativo = false;
    const Nodo *dentro = n;
    while (dentro->clase == NODO_UNARIO && dentro->unario.operador == OP_NEGATIVO)
    {
        negativo = !negativo;
        dentro = dentro->unario.operando;
    }
    if (dentro->clase == NODO_LITERAL && dentro->literal.clase == LIT_INF)
    {
        escribir(g, "%s(%s)", negativo ? "jaen_min" : "jaen_max", tipo_base_c(dentro->tipo.base, n->linea));
        return;
    }

    escribir(g, "%s(%s", n->unario.operador == OP_NO ? "(bool)" : "", simbolo_operador(n->unario.operador));
    generar_expresion(g, n->unario.operando);
    escribir(g, ")");
}

static void generar_binario(Generador *g, const Nodo *n)
{
    bool potencia = n->binario.operador == OP_POT;

    if (potencia)
        escribir(g, n->tipo.base == TIPO_F32 ? "powf(" : n->tipo.base == TIPO_F64 ? "pow(" :
                    n->tipo.base == TIPO_U64 ? "jaen_pot_u(" : "jaen_pot_i(");
    else
        escribir(g, n->tipo.base == TIPO_BOOL ? "(bool)(" : "(");

    generar_expresion(g, n->binario.izquierda);
    if (potencia)
        escribir(g, ", ");
    else
        escribir(g, " %s ", simbolo_operador(n->binario.operador));
    generar_expresion(g, n->binario.derecha);
    if (potencia && es_entero(n->tipo))
    {
        escribir(g, ", ");
        escribir_linea(g, n->linea);
    }
    escribir(g, ")");
}

static void generar_expresion(Generador *g, const Nodo *n)
{
    switch (n->clase)
    {
    case NODO_LITERAL:  generar_literal(g, n);   break;
    case NODO_VARIABLE: generar_variable(g, n);  break;
    case NODO_INDICE:   generar_elemento(g, n);  break;
    case NODO_LISTA:    generar_lista(g, n);     break;
    case NODO_LLAMADA:  generar_llamada(g, n);   break;
    case NODO_UNARIO:   generar_unario(g, n);    break;
    case NODO_BINARIO:  generar_binario(g, n);   break;
    case NODO_CAMPO:
        generar_expresion(g, n->campo.objeto);
        escribir(g, ".c_%s", n->campo.nombre);
        break;
    default:
        error_linea(n->linea, "%s no es una expresion", nombre_clase_nodo(n->clase));
    }
}

// SENTENCIAS

static void generar_sentencia(Generador *g, const Nodo *n);

static void generar_cuerpo(Generador *g, const Nodo *bloque)
{
    g->nivel++;
    for (size_t i = 0; i < bloque->bloque.sentencias.cantidad; i++)
        generar_sentencia(g, bloque->bloque.sentencias.elementos[i]);
    g->nivel--;
}

static void generar_out(Generador *g, const Nodo *n)
{
    for (size_t i = 0; i < n->llamada.argumentos.cantidad; i++)
    {
        const Nodo *argumento = n->llamada.argumentos.elementos[i];
        bool texto = argumento->clase == NODO_LITERAL && argumento->literal.clase == LIT_STR;
        sangria(g);
        escribir(g, texto ? "jaen_out_texto(" : "jaen_out(");
        generar_expresion(g, argumento);
        escribir(g, ");\n");
    }
}

static void generar_redim(Generador *g, const Nodo *n)
{
    const Nodo *array = n->llamada.argumentos.elementos[0];
    const ListaNodos *tamanos = &n->llamada.argumentos.elementos[1]->lista.elementos;
    TipoDato elemento = tipo_elemento(array->tipo);

    sangria(g);
    generar_variable(g, array);
    escribir(g, ".e = jaen_redim(");
    generar_variable(g, array);
    escribir(g, ".e, ");
    generar_variable(g, array);
    escribir(g, ".n, %zu, (int64_t[]){", tamanos->cantidad);
    for (size_t i = 0; i < tamanos->cantidad; i++)
    {
        escribir(g, i == 0 ? "(int64_t)" : ", (int64_t)");
        generar_expresion(g, tamanos->elementos[i]);
    }
    escribir(g, "}, (");
    escribir_tipo(g, elemento, n->linea);
    escribir(g, "[1]){");
    escribir_valor_inicial(g, elemento);
    escribir(g, "}, sizeof(");
    escribir_tipo(g, elemento, n->linea);
    escribir(g, "), ");
    escribir_linea(g, n->linea);
    escribir(g, ");\n");
}

static void generar_copia(Generador *g, const Nodo *valor, TipoDato tipo, int linea, const char *final)
{
    escribir(g, ", &");
    generar_vista(g, valor, tipo);
    escribir(g, ", %zu, sizeof(", tipo.forma.cantidad);
    escribir_tipo(g, tipo_elemento(tipo), linea);
    escribir(g, "), ");
    escribir_linea(g, linea);
    escribir(g, ")%s", final);
}

// v = f(): se queda con los datos sin copiarlos
static void generar_mudanza(Generador *g, const Nodo *n)
{
    const Nodo *lugar = n->asignacion.lugar;
    escribir(g, "{ ");
    escribir_tipo(g, lugar->tipo, n->linea);
    escribir(g, " jaen_nuevo = ");
    generar_expresion(g, n->asignacion.valor);
    escribir(g, "; jaen_soltar(&");
    generar_expresion(g, lugar);
    escribir(g, "); ");
    generar_expresion(g, lugar);
    escribir(g, " = jaen_nuevo; }\n");
}

static void generar_ret_abierto(Generador *g, const Nodo *valor, TipoDato tipo)
{
    if (es_llamada_abierta(valor))
    {
        generar_expresion(g, valor);
        return;
    }

    const Nodo *declaracion = valor->clase == NODO_VARIABLE ? valor->variable.declaracion : NULL;
    bool local = declaracion != NULL && declaracion->clase == NODO_DECL_VAR && !declaracion->decl_var.global;

    escribir(g, "({ ");
    escribir_tipo(g, tipo, valor->linea);
    if (local && valor->tipo.forma.abierta)
    {
        // Una local cede sus datos
        escribir(g, " jaen_r = v_%s; v_%s.e = NULL; jaen_r; })", valor->variable.nombre, valor->variable.nombre);
        return;
    }
    escribir(g, " jaen_r = {0}; jaen_copiar(&jaen_r");
    generar_copia(g, valor, tipo, valor->linea, "; jaen_r; })");
}

static void generar_decl_local(Generador *g, const Nodo *n)
{
    if (es_const_conocida(n))
        return;
    sangria(g);
    escribir_tipo(g, n->tipo, n->linea);
    escribir(g, " v_%s", n->decl_var.nombre);
    if (n->tipo.forma.abierta)
        escribir(g, SOLTAR);
    escribir(g, " = ");
    bool copiar = n->decl_var.valor != NULL && n->tipo.forma.abierta && !es_llamada_abierta(n->decl_var.valor);
    if (n->decl_var.valor != NULL && !copiar)
        generar_expresion(g, n->decl_var.valor);
    else
        escribir_valor_inicial(g, n->tipo);
    escribir(g, ";\n");

    if (copiar)
    {
        sangria(g);
        escribir(g, "jaen_copiar(&v_%s", n->decl_var.nombre);
        generar_copia(g, n->decl_var.valor, n->tipo, n->linea, ";\n");
    }
}

static void generar_if(Generador *g, const Nodo *n)
{
    escribir(g, "if (");
    generar_expresion(g, n->if_.condicion);
    escribir(g, ") {\n");
    generar_cuerpo(g, n->if_.entonces);
    sangria(g);
    escribir(g, "}");

    if (n->if_.si_no == NULL)
    {
        escribir(g, "\n");
    }
    else if (n->if_.si_no->clase == NODO_IF)
    {
        escribir(g, " else ");
        generar_if(g, n->if_.si_no);
    }
    else
    {
        escribir(g, " else {\n");
        generar_cuerpo(g, n->if_.si_no);
        sangria(g);
        escribir(g, "}\n");
    }
}

// Con i <= b, un u8 hasta 255 no acabaria nunca
static void generar_for(Generador *g, const Nodo *n)
{
    const char *nombre = n->for_.nombre;
    const char *tipo = tipo_base_c(n->tipo.base, n->linea);

    sangria(g);
    escribir(g, "{\n");
    g->nivel++;

    sangria(g);
    escribir(g, "%s v_%s = ", tipo, nombre);
    generar_expresion(g, n->for_.desde);
    escribir(g, ";\n");

    sangria(g);
    escribir(g, "const %s jaen_hasta = ", tipo);
    generar_expresion(g, n->for_.hasta);
    escribir(g, ";\n");

    sangria(g);
    escribir(g, "for (bool jaen_sigue = v_%s <= jaen_hasta; jaen_sigue; "
                "jaen_sigue = v_%s < jaen_hasta, v_%s++) {\n", nombre, nombre, nombre);
    generar_cuerpo(g, n->for_.cuerpo);
    sangria(g);
    escribir(g, "}\n");

    g->nivel--;
    sangria(g);
    escribir(g, "}\n");
}

static void generar_sentencia(Generador *g, const Nodo *n)
{
    switch (n->clase)
    {
    case NODO_DECL_VAR:
        generar_decl_local(g, n);
        break;

    case NODO_ASIGNACION:
        sangria(g);
        if (es_llamada_abierta(n->asignacion.valor))
        {
            generar_mudanza(g, n);
            break;
        }
        if (n->asignacion.lugar->tipo.forma.abierta)
        {
            escribir(g, "jaen_copiar(&");
            generar_expresion(g, n->asignacion.lugar);
            generar_copia(g, n->asignacion.valor, n->asignacion.lugar->tipo, n->linea, ";\n");
            break;
        }
        generar_expresion(g, n->asignacion.lugar);
        escribir(g, " %s ", simbolo_operador(n->asignacion.operador));
        generar_expresion(g, n->asignacion.valor);
        escribir(g, ";\n");
        break;

    case NODO_INCREMENTO:
        sangria(g);
        generar_expresion(g, n->incremento.lugar);
        escribir(g, "%s;\n", simbolo_operador(n->incremento.operador));
        break;

    case NODO_LLAMADA:
        if (strcmp(n->llamada.nombre, "out") == 0)
        {
            generar_out(g, n);
            break;
        }
        if (strcmp(n->llamada.nombre, "redim") == 0)
        {
            generar_redim(g, n);
            break;
        }
        sangria(g);
        if (es_llamada_abierta(n))
        {
            escribir(g, "jaen_soltar((");
            escribir_tipo(g, n->tipo, n->linea);
            escribir(g, "[1]){");
            generar_llamada(g, n);
            escribir(g, "});\n");
            break;
        }
        generar_llamada(g, n);
        escribir(g, ";\n");
        break;

    case NODO_IF:
        sangria(g);
        generar_if(g, n);
        break;

    case NODO_WHILE:
        sangria(g);
        escribir(g, "while (");
        generar_expresion(g, n->while_.condicion);
        escribir(g, ") {\n");
        generar_cuerpo(g, n->while_.cuerpo);
        sangria(g);
        escribir(g, "}\n");
        break;

    case NODO_FOR:
        generar_for(g, n);
        break;

    case NODO_RET:
        sangria(g);
        escribir(g, "return");
        if (n->ret.valor != NULL)
        {
            escribir(g, " ");
            if (g->funcion->funcion.tipo_retorno.forma.abierta)
                generar_ret_abierto(g, n->ret.valor, g->funcion->funcion.tipo_retorno);
            else
                generar_expresion(g, n->ret.valor);
        }
        escribir(g, ";\n");
        break;

    case NODO_BREAK:
        sangria(g);
        escribir(g, "break;\n");
        break;

    case NODO_CONTINUE:
        sangria(g);
        escribir(g, "continue;\n");
        break;

    default:
        error_linea(n->linea, "%s no es una sentencia", nombre_clase_nodo(n->clase));
    }
}

// FUNCIONES

static void generar_global(Generador *g, const Nodo *n)
{
    if (es_const_conocida(n))
        return;
    escribir(g, "static ");
    escribir_tipo(g, n->tipo, n->linea);
    escribir(g, " ");
    escribir_nombre(g, 'v', n->modulo, n->decl_var.nombre);
    escribir(g, " = ");
    escribir_valor_inicial(g, n->tipo);
    escribir(g, ";\n");
}

static void generar_cabecera(Generador *g, const Nodo *n)
{
    const ListaNodos *parametros = &n->funcion.parametros;

    if (es_main(n))
    {
        escribir(g, parametros->cantidad == 0 ? "int main(void)" : "int main(int jaen_argc, char **jaen_argv)");
        return;
    }
    escribir_tipo(g, n->funcion.tipo_retorno, n->linea);
    escribir(g, " ");
    escribir_nombre(g, 'f', n->modulo, n->funcion.nombre);
    escribir(g, "(%s", parametros->cantidad == 0 ? "void" : "");
    for (size_t i = 0; i < parametros->cantidad; i++)
    {
        const Nodo *p = parametros->elementos[i];
        bool puntero = es_puntero(p);
        escribir(g, "%s%s", i > 0 ? ", " : "", puntero && !p->parametro.modificable ? "const " : "");
        escribir_tipo(g, p->parametro.tipo, p->linea);
        escribir(g, " %sv_%s", puntero ? "*" : "", p->parametro.nombre);
    }
    escribir(g, ")");
}

static void generar_funcion(Generador *g, const Nodo *n)
{
    escribir(g, "\n");
    generar_cabecera(g, n);
    escribir(g, "\n{\n");
    g->funcion = n;
    if (es_main(n) && n->funcion.parametros.cantidad > 0)
    {
        const Nodo *argv = n->funcion.parametros.elementos[1];
        escribir(g, "    int32_t v_%s = jaen_argc;\n    ", n->funcion.parametros.elementos[0]->parametro.nombre);
        escribir_tipo(g, argv->tipo, n->linea);
        escribir(g, " v_%s = {(const char **)jaen_argv, {jaen_argc}};\n", argv->parametro.nombre);
    }
    if (es_main(n))
        escribir(g, "    jaen_iniciar_globales();\n");
    generar_cuerpo(g, n->funcion.cuerpo);
    escribir(g, "}\n");
}

typedef struct { size_t modulo, declaracion; } Recorrido;

static const Nodo *siguiente(const Modulos *modulos, Recorrido *r, ClaseNodo clase)
{
    for (; r->modulo < modulos->cantidad; r->modulo++, r->declaracion = 0)
    {
        const Modulo *m = modulos->elementos[r->modulo];
        errores_fichero(m->nombre);
        while (r->declaracion < m->programa->programa.declaraciones.cantidad)
        {
            const Nodo *n = m->programa->programa.declaraciones.elementos[r->declaracion++];
            if (n->clase == clase)
                return n;
        }
    }
    errores_fichero(NULL);
    return NULL;
}

void generador_main(const Modulos *modulos, FILE *salida)
{
    Generador g = { .salida = salida };
    const Nodo *n;

    escribir(&g, "%s\n", PRELUDIO);

    // Tipos
    definir_tipo(&g, LETRAS, 0);
    for (size_t i = 0; i < modulos->cantidad; i++)
    {
        errores_fichero(modulos->elementos[i]->nombre);
        definir_tipos(&g, modulos->elementos[i]->programa);
    }
    escribir(&g, "\n");

    // Prototipos
    for (Recorrido r = {0}; (n = siguiente(modulos, &r, NODO_FUNCION)) != NULL; )
    {
        generar_cabecera(&g, n);
        escribir(&g, ";\n");
    }
    escribir(&g, "\n");

    // Globales
    for (Recorrido r = {0}; (n = siguiente(modulos, &r, NODO_DECL_VAR)) != NULL; )
        generar_global(&g, n);
    escribir(&g, "\nstatic inline void jaen_iniciar_globales(void)\n{\n");
    for (Recorrido r = {0}; (n = siguiente(modulos, &r, NODO_DECL_VAR)) != NULL; )
    {
        if (n->decl_var.valor == NULL || es_const_conocida(n))
            continue;
        bool copiar = n->tipo.forma.abierta && !es_llamada_abierta(n->decl_var.valor);
        escribir(&g, copiar ? "    jaen_copiar(&" : "    ");
        escribir_nombre(&g, 'v', n->modulo, n->decl_var.nombre);
        if (copiar)
        {
            generar_copia(&g, n->decl_var.valor, n->tipo, n->linea, ";\n");
            continue;
        }
        escribir(&g, " = ");
        generar_expresion(&g, n->decl_var.valor);
        escribir(&g, ";\n");
    }
    escribir(&g, "}\n");

    // Funciones
    for (Recorrido r = {0}; (n = siguiente(modulos, &r, NODO_FUNCION)) != NULL; )
        generar_funcion(&g, n);

    free(g.definidos);
    free(g.temporales);
}
