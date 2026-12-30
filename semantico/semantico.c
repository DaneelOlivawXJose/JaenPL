#include "semantico.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tipos.h"
#include "../errores/errores.h"
#include "../parser/parser.h"

typedef struct {
    const Modulo *modulo;

    // Las variables visibles ahora mismo
    Nodo **variables;
    size_t cantidad;
    size_t capacidad;

    const Nodo *funcion;
    int bucles;
} Semantico;

// NOMBRES

static bool iguales(const char *a, const char *b)
{
    return strcmp(a, b) == 0;
}

static bool es_del_lenguaje(const char *nombre)
{
    return iguales(nombre, "out") || iguales(nombre, "len") || iguales(nombre, "redim") ||
           iguales(nombre, "a_str") ||
           tipo_casteo(nombre) != TIPO_NINGUNO;
}

static const char *nombre_declaracion(const Nodo *n)
{
    if (n->clase == NODO_FUNCION) return n->funcion.nombre;
    if (n->clase == NODO_STRUCT)  return n->struct_.nombre;
    return NULL;
}

static const char *nombre_variable(const Nodo *n)
{
    switch (n->clase)
    {
    case NODO_DECL_VAR:  return n->decl_var.nombre;
    case NODO_PARAMETRO: return n->parametro.nombre;
    default:             return n->for_.nombre;
    }
}

static Nodo *buscar_propia(const Modulo *m, const char *nombre)
{
    const ListaNodos *declaraciones = &m->programa->programa.declaraciones;
    for (size_t i = 0; i < declaraciones->cantidad; i++)
    {
        const char *otro = nombre_declaracion(declaraciones->elementos[i]);
        if (otro != NULL && iguales(otro, nombre))
            return declaraciones->elementos[i];
    }
    return NULL;
}

static Nodo *buscar_global(const Modulo *m, const char *nombre)
{
    const ListaNodos *declaraciones = &m->programa->programa.declaraciones;
    for (size_t i = 0; i < declaraciones->cantidad; i++)
        if (declaraciones->elementos[i]->clase == NODO_DECL_VAR &&
            iguales(declaraciones->elementos[i]->decl_var.nombre, nombre))
            return declaraciones->elementos[i];
    return NULL;
}

static bool es_const(const Nodo *declaracion)
{
    return declaracion->clase == NODO_DECL_VAR && declaracion->decl_var.constante;
}

static bool exporta(const Modulo *m, const char *nombre)
{
    const ListaNodos *exports = &m->programa->programa.exports;
    for (size_t i = 0; i < exports->cantidad; i++)
        if (iguales(exports->elementos[i]->export.nombre, nombre))
            return true;
    return false;
}

static Nodo *buscar_declaracion(const Modulo *m, const char *nombre)
{
    Nodo *n = buscar_propia(m, nombre);
    for (size_t i = 0; n == NULL && i < m->cantidad_imports; i++)
        if (exporta(m->imports[i], nombre))
            n = buscar_propia(m->imports[i], nombre);
    return n;
}

static _Noreturn void error_no_existe(const Modulo *m, const char *que, const char *nombre, int linea)
{
    for (size_t i = 0; i < m->cantidad_imports; i++)
        if (buscar_propia(m->imports[i], nombre) != NULL)
            error_linea(linea, "%s %s esta en \"%s\", pero no aparece en su export",
                        que, nombre, m->imports[i]->nombre);
    error_linea(linea, "%s %s no existe", que, nombre);
}

static _Noreturn void error_no_existe_variable(const Modulo *m, const char *nombre, int linea)
{
    for (size_t i = 0; i < m->cantidad_imports; i++)
    {
        const Nodo *n = buscar_global(m->imports[i], nombre);
        if (n != NULL && es_const(n))
            error_linea(linea, "la const %s esta en \"%s\", pero no aparece en su export",
                        nombre, m->imports[i]->nombre);
    }
    error_linea(linea, "la variable %s no existe", nombre);
}

static Nodo *buscar_variable(const Semantico *s, const char *nombre)
{
    for (size_t i = s->cantidad; i > 0; i--)
        if (iguales(nombre_variable(s->variables[i - 1]), nombre))
            return s->variables[i - 1];
    return NULL;
}

static void agregar_variable(Semantico *s, Nodo *n)
{
    const char *nombre = nombre_variable(n);
    if (buscar_variable(s, nombre) != NULL)
    {
        for (size_t i = 0; i < s->modulo->cantidad_imports; i++)
            if (buscar_variable(s, nombre) == buscar_global(s->modulo->imports[i], nombre))
                error_linea(n->linea, "%s ya viene del import \"%s\"", nombre, s->modulo->imports[i]->nombre);
        error_linea(n->linea, "ya hay una variable que se llama %s", nombre);
    }

    if (s->cantidad == s->capacidad)
    {
        s->capacidad = s->capacidad == 0 ? 16 : s->capacidad * 2;
        Nodo **nuevas = realloc(s->variables, s->capacidad * sizeof *nuevas);
        if (nuevas == NULL)
        {
            fprintf(stderr, "No queda memoria en el semantico\n");
            exit(EXIT_FAILURE);
        }
        s->variables = nuevas;
    }
    s->variables[s->cantidad++] = n;
}

// Como en C: los enteros pequenos pasan a i32
static Tipo tipo_aritmetico(Tipo a, Tipo b)
{
    static const Tipo DE_MAYOR_A_MENOR[] = { TIPO_F64, TIPO_F32, TIPO_U64, TIPO_I64, TIPO_U32 };

    for (size_t i = 0; i < sizeof DE_MAYOR_A_MENOR / sizeof DE_MAYOR_A_MENOR[0]; i++)
        if (a == DE_MAYOR_A_MENOR[i] || b == DE_MAYOR_A_MENOR[i])
            return DE_MAYOR_A_MENOR[i];
    return TIPO_I32;
}

static Tipo promocionar(Tipo t)
{
    return tipo_aritmetico(t, t);
}

// CONSTANTES

__extension__ typedef __int128 Entero;

static const Entero LIMITE = (Entero)1 << 80;

static bool valor_constante(const Nodo *n, Entero *valor)
{
    Entero a, b;

    if (n->clase == NODO_LITERAL && n->literal.clase == LIT_ENTERO)
    {
        *valor = n->literal.entero;
        return true;
    }
    if (n->clase == NODO_VARIABLE)
    {
        const Nodo *d = n->variable.declaracion;
        if (d == NULL || d->clase != NODO_DECL_VAR || d->decl_var.estado != CONST_CONOCIDA)
            return false;
        *valor = d->decl_var.negativo ? -(Entero)d->decl_var.numero : (Entero)d->decl_var.numero;
        return true;
    }
    if (n->clase == NODO_UNARIO && n->unario.operador == OP_NEGATIVO && valor_constante(n->unario.operando, &a))
    {
        *valor = -a;
        return true;
    }
    if (n->clase != NODO_BINARIO || !valor_constante(n->binario.izquierda, &a) ||
        !valor_constante(n->binario.derecha, &b))
        return false;

    // Para no desbordar Entero
    if (a > LIMITE || a < -LIMITE || b > LIMITE || b < -LIMITE)
        return false;
    switch (n->binario.operador)
    {
    case OP_SUMA:  *valor = a + b; return true;
    case OP_RESTA: *valor = a - b; return true;
    case OP_DIV:   if (b == 0) return false; *valor = a / b; return true;
    case OP_RESTO: if (b == 0) return false; *valor = a % b; return true;
    case OP_MUL:
        if (a > INT32_MAX || a < INT32_MIN || b > INT32_MAX || b < INT32_MIN)
            return false;
        *valor = a * b;
        return true;
    default:
        return false;
    }
}

static bool es_numero_escrito(const Nodo *n)
{
    if (n->clase == NODO_UNARIO)
        return es_numero_escrito(n->unario.operando);
    if (n->clase == NODO_BINARIO)
        return es_numero_escrito(n->binario.izquierda) && es_numero_escrito(n->binario.derecha);
    return n->clase == NODO_LITERAL && (n->literal.clase == LIT_ENTERO || n->literal.clase == LIT_DECIMAL);
}

static void comprobar_que_cabe(const Nodo *n, TipoDato tipo)
{
    Entero minimo, maximo, valor;
    switch (tipo.base)
    {
    case TIPO_U8:   minimo = 0;         maximo = UINT8_MAX;  break;
    case TIPO_U16:  minimo = 0;         maximo = UINT16_MAX; break;
    case TIPO_U32:  minimo = 0;         maximo = UINT32_MAX; break;
    case TIPO_U64:  minimo = 0;         maximo = UINT64_MAX; break;
    case TIPO_I8:   minimo = INT8_MIN;  maximo = INT8_MAX;   break;
    case TIPO_I16:  minimo = INT16_MIN; maximo = INT16_MAX;  break;
    case TIPO_I32:  minimo = INT32_MIN; maximo = INT32_MAX;  break;
    case TIPO_I64:  minimo = INT64_MIN; maximo = INT64_MAX;  break;
    default:        return;
    }

    if (es_decimal(n->tipo) && es_numero_escrito(n))
        error_linea(n->linea, "aqui hace falta un %s, y hay un numero con decimales", texto_tipo(tipo).texto);
    if (!valor_constante(n, &valor) || (valor >= minimo && valor <= maximo))
        return;

    if (valor < 0)
        error_linea(n->linea, "el numero no cabe en un %s: el minimo es %lld", texto_tipo(tipo).texto, (long long)minimo);
    error_linea(n->linea, "el numero no cabe en un %s: el maximo es %llu", texto_tipo(tipo).texto,
                (unsigned long long)maximo);
}

// TAMANOS

// Las const globales valen aunque esten mas abajo
static Nodo *buscar_para_tamano(const Semantico *s, const char *nombre)
{
    Nodo *n = buscar_variable(s, nombre);
    return n != NULL ? n : buscar_global(s->modulo, nombre);
}

static void mirar_const(const Semantico *s, Nodo *declaracion);

static void enlazar_consts(const Semantico *s, Nodo *n)
{
    switch (n->clase)
    {
    case NODO_VARIABLE:
    {
        Nodo *declaracion = buscar_para_tamano(s, n->variable.nombre);
        if (declaracion == NULL || !es_const(declaracion))
            return;
        if (declaracion->decl_var.estado == CONST_MIRANDO)
            error_linea(declaracion->linea, "el valor de %s depende de si mismo", n->variable.nombre);
        mirar_const(s, declaracion);
        n->variable.declaracion = declaracion;
        break;
    }
    case NODO_UNARIO:
        enlazar_consts(s, n->unario.operando);
        break;
    case NODO_BINARIO:
        enlazar_consts(s, n->binario.izquierda);
        enlazar_consts(s, n->binario.derecha);
        break;
    default:
        break;
    }
}

static void mirar_const(const Semantico *s, Nodo *declaracion)
{
    DatosDeclVar *d = &declaracion->decl_var;
    if (d->estado != CONST_SIN_MIRAR)
        return;

    d->estado = CONST_MIRANDO;
    enlazar_consts(s, d->valor);

    Entero valor;
    bool entera = d->tipo.base == TIPO_NINGUNO || es_entero(d->tipo);
    if (entera && valor_constante(d->valor, &valor) && valor >= INT64_MIN && valor <= UINT64_MAX)
    {
        d->negativo = valor < 0;
        d->numero = (uint64_t)(valor < 0 ? -valor : valor);
        d->estado = CONST_CONOCIDA;
    }
    else
    {
        d->estado = CONST_DESCONOCIDA;
    }
}

// Busca que variable tiene la culpa del error
static void culpar(const Semantico *s, const Nodo *n, int linea)
{
    if (n->clase == NODO_UNARIO)
        culpar(s, n->unario.operando, linea);
    if (n->clase == NODO_BINARIO)
    {
        culpar(s, n->binario.izquierda, linea);
        culpar(s, n->binario.derecha, linea);
    }
    if (n->clase != NODO_VARIABLE)
        return;

    const char *nombre = n->variable.nombre;
    const Nodo *declaracion = buscar_para_tamano(s, nombre);
    if (declaracion == NULL)
        error_no_existe_variable(s->modulo, nombre, linea);
    if (!es_const(declaracion))
        error_linea(linea, "%s no es const, y aqui es el tamano de un array (si tiene que cambiar, "
                           "declara el array sin tamano, como f32[] v, y usa redim)", nombre);
    if (declaracion->decl_var.estado != CONST_CONOCIDA)
        error_linea(linea, "%s no vale como tamano de un array: tiene que ser un entero que se sepa al compilar",
                    nombre);
}

static void calcular_tamanos(const Semantico *s, TipoDato *tipo, int linea)
{
    Entero total = 1;
    for (size_t i = 0; i < tipo->forma.cantidad; i++)
    {
        Nodo *medida = tipo->medidas->lista.elementos.elementos[i];
        Entero valor;
        enlazar_consts(s, medida);
        if (!valor_constante(medida, &valor))
        {
            culpar(s, medida, linea);
            error_linea(linea, "el tamano de un array tiene que ser un entero que se sepa al compilar");
        }
        if (valor <= 0)
            error_linea(linea, "un array tiene que tener al menos un elemento");
        if (valor > INT32_MAX / total)
            error_linea(linea, "el array es demasiado grande");
        total *= valor;
        tipo->forma.tamano[i] = (size_t)valor;
    }
}

static void resolver_tipo(const Semantico *s, TipoDato *tipo, int linea)
{
    if (tipo->medidas != NULL)
        calcular_tamanos(s, tipo, linea);
    if (tipo->base != TIPO_STRUCT)
        return;
    tipo->definicion = buscar_declaracion(s->modulo, tipo->nombre);
    if (tipo->definicion == NULL)
        error_no_existe(s->modulo, "el struct", tipo->nombre, linea);
    if (tipo->definicion->clase != NODO_STRUCT)
        error_linea(linea, "%s es una funcion, no un struct", tipo->nombre);
}

// EXPRESIONES

static TipoDato analizar(Semantico *s, Nodo *n, TipoDato esperado);

static bool es_inf(const Nodo *n)
{
    return n->clase == NODO_LITERAL && n->literal.clase == LIT_INF;
}

static bool da_bool(Operador operador)
{
    switch (operador)
    {
    case OP_IGUAL:
    case OP_DISTINTO:
    case OP_MENOR:
    case OP_MENOR_IGUAL:
    case OP_MAYOR:
    case OP_MAYOR_IGUAL:
    case OP_Y:
    case OP_O:
        return true;
    default:
        return false;
    }
}

// inf saca su tipo de fuera
static bool busca_tipo(const Nodo *n)
{
    if (n->clase == NODO_UNARIO)
        return n->unario.operador != OP_NO && busca_tipo(n->unario.operando);
    if (n->clase == NODO_BINARIO)
        return !da_bool(n->binario.operador) &&
               (busca_tipo(n->binario.izquierda) || busca_tipo(n->binario.derecha));
    return es_inf(n);
}

static bool es_constante(const Nodo *n)
{
    if (n->clase == NODO_UNARIO)
        return n->unario.operador != OP_NO && es_constante(n->unario.operando);
    if (n->clase == NODO_BINARIO)
        return !da_bool(n->binario.operador) &&
               es_constante(n->binario.izquierda) && es_constante(n->binario.derecha);
    return es_inf(n) || (n->clase == NODO_LITERAL && n->literal.clase == LIT_ENTERO);
}

static void comprobar_compatible(const Nodo *n, TipoDato t, TipoDato esperado)
{
    if (t.base == TIPO_VOID)
        error_linea(n->linea, "%s no devuelve nada: no se puede usar como un valor", n->llamada.nombre);

    if (esperado.base == TIPO_NINGUNO)
    {
        if (es_array(t) || es_struct(t))
            error_linea(n->linea, "aqui hace falta un solo valor, y hay un %s", texto_tipo(t).texto);
        return;
    }

    bool tienen_que_coincidir = es_array(t) || es_array(esperado) || es_struct(t) || es_struct(esperado) ||
                                t.base == TIPO_STR || esperado.base == TIPO_STR;
    if (tienen_que_coincidir && !mismo_tipo(t, esperado))
        error_linea(n->linea, "aqui hace falta un %s, y hay un %s", texto_tipo(esperado).texto, texto_tipo(t).texto);
}

static void analizar_valor(Semantico *s, Nodo *n, TipoDato esperado)
{
    TipoDato t = analizar(s, n, esperado);
    comprobar_compatible(n, t, esperado);
    if (!es_array(esperado))
        comprobar_que_cabe(n, esperado);
}

static void comprobar_operable(const Nodo *n, TipoDato t)
{
    if (t.base == TIPO_VOID)
        error_linea(n->linea, "%s no devuelve nada: no se puede usar como un valor", n->llamada.nombre);
    if (es_array(t))
        error_linea(n->linea, "no se puede operar con un array entero: hazlo elemento a elemento");
    if (es_struct(t))
        error_linea(n->linea, "no se puede operar con un struct entero: hazlo campo a campo");
    if (t.base == TIPO_STR)
        error_linea(n->linea, "todavia no se puede operar con un str");
}

static TipoDato analizar_operando(Semantico *s, Nodo *n, TipoDato esperado)
{
    TipoDato t = analizar(s, n, esperado);
    comprobar_operable(n, t);
    return t;
}

// x < inf: el tipo de inf es el de x
static void analizar_pareja(Semantico *s, Nodo *a, Nodo *b)
{
    if (busca_tipo(a) && !busca_tipo(b))
    {
        TipoDato t = analizar_operando(s, b, SIN_TIPO);
        analizar_operando(s, a, es_constante(b) ? SIN_TIPO : t);
        return;
    }
    TipoDato t = analizar_operando(s, a, SIN_TIPO);
    analizar_operando(s, b, busca_tipo(b) && !es_constante(a) && !busca_tipo(a) ? t : SIN_TIPO);
}

static void comprobar_condicion(const Nodo *n, const char *donde)
{
    if (n->tipo.base != TIPO_BOOL && !es_entero(n->tipo))
        error_linea(n->linea, "%s tiene que ser un bool o un entero, y es un %s", donde, texto_tipo(n->tipo).texto);
}

static void comprobar_division(const Nodo *divisor, TipoDato resultado)
{
    Entero valor;
    if (es_entero(resultado) && valor_constante(divisor, &valor) && valor == 0)
        error_linea(divisor->linea, "division entre cero");
}

static TipoDato analizar_binario(Semantico *s, Nodo *n, TipoDato esperado)
{
    Operador operador = n->binario.operador;
    Nodo *izquierda = n->binario.izquierda;
    Nodo *derecha = n->binario.derecha;

    if (operador == OP_Y || operador == OP_O)
    {
        analizar_operando(s, izquierda, SIN_TIPO);
        analizar_operando(s, derecha, SIN_TIPO);
        comprobar_condicion(izquierda, "cada lado de && y ||");
        comprobar_condicion(derecha, "cada lado de && y ||");
        return tipo_simple(TIPO_BOOL);
    }

    bool de_fuera = !da_bool(operador) && esperado.base != TIPO_NINGUNO &&
                    !es_array(esperado) && !es_struct(esperado);
    if (de_fuera)
    {
        analizar_operando(s, izquierda, esperado);
        analizar_operando(s, derecha, esperado);
    }
    else
    {
        analizar_pareja(s, izquierda, derecha);
    }
    if (da_bool(operador))
        return tipo_simple(TIPO_BOOL);

    switch (operador)
    {
    case OP_RESTO:
    case OP_AND_BITS:
    case OP_OR_BITS:
    case OP_XOR_BITS:
    case OP_SHL:
    case OP_SHR:
        if (es_decimal(izquierda->tipo) || es_decimal(derecha->tipo))
            error_linea(n->linea, "%s solo vale para enteros", simbolo_operador(operador));
        break;
    default:
        break;
    }

    if (operador == OP_SHL || operador == OP_SHR)
        return tipo_simple(promocionar(izquierda->tipo.base));

    TipoDato t = tipo_simple(tipo_aritmetico(izquierda->tipo.base, derecha->tipo.base));
    if (operador == OP_DIV || operador == OP_RESTO)
        comprobar_division(derecha, t);
    if (operador == OP_POT && es_entero(t))
    {
        // 2 ** -1 es 0.5
        Entero exponente;
        if (valor_constante(derecha, &exponente) && exponente < 0)
            t.base = TIPO_F64;
        else if (t.base != TIPO_U64)
            t.base = TIPO_I64;
    }
    return t;
}

static TipoDato analizar_unario(Semantico *s, Nodo *n, TipoDato esperado)
{
    Nodo *operando = n->unario.operando;

    if (n->unario.operador == OP_NO)
    {
        analizar_operando(s, operando, SIN_TIPO);
        comprobar_condicion(operando, "lo que va detras de !");
        return tipo_simple(TIPO_BOOL);
    }

    TipoDato t = analizar_operando(s, operando, esperado);
    if (n->unario.operador == OP_NOT_BITS && es_decimal(t))
        error_linea(n->linea, "~ solo vale para enteros");

    // -inf sigue siendo de su tipo
    if (busca_tipo(operando))
        return t;
    return tipo_simple(promocionar(t.base));
}

static TipoDato analizar_literal(const Nodo *n, TipoDato esperado)
{
    switch (n->literal.clase)
    {
    case LIT_ENTERO:
        if (n->literal.entero <= INT32_MAX) return tipo_simple(TIPO_I32);
        if (n->literal.entero <= INT64_MAX) return tipo_simple(TIPO_I64);
        return tipo_simple(TIPO_U64);
    case LIT_DECIMAL: return tipo_simple(TIPO_F64);
    case LIT_CHAR:    return tipo_simple(TIPO_CHAR);
    case LIT_STR:     return tipo_simple(TIPO_STR);
    case LIT_BOOL:    return tipo_simple(TIPO_BOOL);
    case LIT_INF:     break;
    }

    if (esperado.base == TIPO_NINGUNO)
        error_linea(n->linea, "aqui no se sabe de que tipo es inf: guardalo antes en una variable con tipo");
    if (!es_entero(esperado) && !es_decimal(esperado))
        error_linea(n->linea, "inf solo vale para numeros, y aqui hace falta un %s", texto_tipo(esperado).texto);
    return esperado;
}

static void analizar_lista_array(Semantico *s, Nodo *n, TipoDato esperado)
{
    const ListaNodos *elementos = &n->lista.elementos;

    if (esperado.base == TIPO_NINGUNO)
        error_linea(n->linea, "aqui no se sabe de que tipo es la lista: guardala antes en un array con tipo");
    if (!es_array(esperado))
        error_linea(n->linea, "aqui hace falta un %s, y hay una lista", texto_tipo(esperado).texto);
    if (elementos->cantidad != esperado.forma.tamano[0])
        error_linea(n->linea, "la lista tiene %zu elementos, y hace falta un %s",
                    elementos->cantidad, texto_tipo(esperado).texto);

    TipoDato dentro = tipo_fila(esperado);
    for (size_t i = 0; i < elementos->cantidad; i++)
    {
        Nodo *elemento = elementos->elementos[i];
        if (es_array(dentro) && (elemento->clase != NODO_LISTA || elemento->lista.llaves))
            error_linea(elemento->linea, "aqui hace falta una lista con los %zu elementos de un %s",
                        dentro.forma.tamano[0], texto_tipo(dentro).texto);
        analizar_valor(s, elemento, dentro);
    }
}

static void analizar_lista_struct(Semantico *s, Nodo *n, TipoDato esperado)
{
    const ListaNodos *elementos = &n->lista.elementos;

    if (esperado.base == TIPO_NINGUNO)
        error_linea(n->linea, "aqui no se sabe de que struct son los { }: guardalos antes en una variable con tipo");
    if (!es_struct(esperado))
        error_linea(n->linea, "aqui hace falta un %s, y hay un struct entre { }", texto_tipo(esperado).texto);

    const ListaNodos *miembros = &esperado.definicion->struct_.miembros;
    if (elementos->cantidad != miembros->cantidad)
        error_linea(n->linea, "un %s tiene %zu campos, y aqui hay %zu",
                    texto_tipo(esperado).texto, miembros->cantidad, elementos->cantidad);
    for (size_t i = 0; i < elementos->cantidad; i++)
        analizar_valor(s, elementos->elementos[i], miembros->elementos[i]->miembro.tipo);
}

static const char *texto_de(const Nodo *n)
{
    if (n->clase == NODO_VARIABLE) return n->variable.nombre;
    if (n->clase == NODO_CAMPO)    return n->campo.nombre;
    return "eso";
}

static TipoDato analizar_letra(Semantico *s, Nodo *n)
{
    const ListaNodos *indices = &n->indice.indices;
    Entero valor;

    if (indices->cantidad != 1)
        error_linea(n->linea, "%s es un str: necesita 1 indice, y aqui hay %zu",
                    texto_de(n->indice.array), indices->cantidad);
    analizar_operando(s, indices->elementos[0], SIN_TIPO);
    if (!es_entero(indices->elementos[0]->tipo))
        error_linea(n->linea, "el indice de un str tiene que ser un numero entero");
    if (valor_constante(indices->elementos[0], &valor) && valor < 0)
        error_linea(n->linea, "el indice %lld se sale de %s: el primero es el 0",
                    (long long)valor, texto_de(n->indice.array));
    return tipo_simple(TIPO_CHAR);
}

static TipoDato analizar_indice(Semantico *s, Nodo *n)
{
    Nodo *array = n->indice.array;
    const ListaNodos *indices = &n->indice.indices;
    TipoDato t = analizar(s, array, SIN_TIPO);

    if (mismo_tipo(t, tipo_simple(TIPO_STR)))
        return analizar_letra(s, n);
    if (!es_array(t))
        error_linea(n->linea, "%s no es un array, es un %s", texto_de(array), texto_tipo(t).texto);
    if (indices->cantidad != t.forma.cantidad)
        error_linea(n->linea, "%s es un %s: necesita %zu indices, y aqui hay %zu",
                    texto_de(array), texto_tipo(t).texto, t.forma.cantidad, indices->cantidad);

    for (size_t d = 0; d < indices->cantidad; d++)
    {
        Nodo *indice = indices->elementos[d];
        size_t tamano = t.forma.tamano[d];
        Entero valor;

        analizar_operando(s, indice, SIN_TIPO);
        if (!es_entero(indice->tipo))
            error_linea(n->linea, "el indice de un array tiene que ser un numero entero");
        if (!valor_constante(indice, &valor))
            continue;

        if (t.forma.abierta)
        {
            if (valor < 0)
                error_linea(n->linea, "el indice %lld se sale de %s: el primero es el 0",
                            (long long)valor, texto_de(array));
            continue;
        }
        if (valor >= 0 && valor < (Entero)tamano)
            continue;
        if (t.forma.cantidad == 1)
            error_linea(n->linea, "el indice %lld se sale de %s, que va de 0 a %zu",
                        (long long)valor, texto_de(array), tamano - 1);
        error_linea(n->linea, "el indice %lld se sale de la dimension %zu de %s, que va de 0 a %zu",
                    (long long)valor, d, texto_de(array), tamano - 1);
    }
    return tipo_elemento(t);
}

static TipoDato analizar_campo(Semantico *s, Nodo *n)
{
    TipoDato t = analizar(s, n->campo.objeto, SIN_TIPO);
    if (!es_struct(t))
        error_linea(n->linea, "%s no es un struct, es un %s", texto_de(n->campo.objeto), texto_tipo(t).texto);

    const ListaNodos *miembros = &t.definicion->struct_.miembros;
    for (size_t i = 0; i < miembros->cantidad; i++)
        if (iguales(miembros->elementos[i]->miembro.nombre, n->campo.nombre))
            return miembros->elementos[i]->miembro.tipo;
    error_linea(n->linea, "un %s no tiene ningun campo %s", texto_tipo(t).texto, n->campo.nombre);
}

// LLAMADAS

static void comprobar_modificable(const Nodo *lugar, const char *funcion, int linea)
{
    for (const Nodo *n = lugar; n->clase != NODO_VARIABLE; )
    {
        const Nodo *dentro = n->clase == NODO_INDICE ? n->indice.array : n->campo.objeto;
        if (n->clase == NODO_INDICE && !es_array(dentro->tipo))
            error_linea(linea, "las letras de un str no se pueden modificar");
        n = dentro;
    }

    const Nodo *variable = raiz_lugar(lugar);
    const Nodo *declaracion = variable->variable.declaracion;
    const char *nombre = variable->variable.nombre;

    const char *que;
    if (declaracion->clase == NODO_PARAMETRO && !declaracion->parametro.modificable)
        que = "un parametro sin *";
    else if (declaracion->clase == NODO_FOR)
        que = "la variable de un for";
    else if (es_const(declaracion))
        que = "una const";
    else
        return;

    if (funcion == NULL)
        error_linea(linea, "%s es %s: no se puede modificar", nombre, que);
    error_linea(linea, "%s es %s, y %s lo modifica", nombre, que, funcion);
}

static TipoDato tipo_de_lista(const Nodo *n, TipoDato esperado)
{
    TipoDato t = tipo_elemento(esperado);
    t.forma.cantidad = esperado.forma.cantidad;
    const Nodo *dentro = n;
    for (size_t d = 0; d < t.forma.cantidad; d++)
    {
        if (dentro->clase != NODO_LISTA || dentro->lista.llaves)
            error_linea(n->linea, "a la lista le faltan dimensiones: aqui hace falta un %s",
                        texto_tipo(esperado).texto);
        t.forma.tamano[d] = dentro->lista.elementos.cantidad;
        dentro = dentro->lista.elementos.elementos[0];
    }
    return t;
}

static void analizar_valor_abierto(Semantico *s, Nodo *n, TipoDato esperado)
{
    if (n->clase == NODO_LISTA && !n->lista.llaves)
    {
        analizar_valor(s, n, tipo_de_lista(n, esperado));
        return;
    }
    TipoDato t = analizar(s, n, n->clase == NODO_LISTA ? esperado : SIN_TIPO);
    if (t.base != esperado.base || t.definicion != esperado.definicion ||
        t.forma.cantidad != esperado.forma.cantidad)
        error_linea(n->linea, "aqui hace falta un %s, y hay un %s",
                    texto_tipo(esperado).texto, texto_tipo(t).texto);
}

static void analizar_argumento(Semantico *s, Nodo *n, const Nodo *f, const Nodo *parametro)
{
    TipoDato esperado = parametro->parametro.tipo;
    bool modificable = parametro->parametro.modificable;

    if (esperado.forma.abierta)
    {
        analizar_valor_abierto(s, n, esperado);
        if (modificable && es_lugar(n))
            comprobar_modificable(n, f->funcion.nombre, n->linea);
        return;
    }

    // Con * tiene que ser el mismo tipo
    if (modificable && es_lugar(n))
    {
        TipoDato t = analizar(s, n, SIN_TIPO);
        comprobar_compatible(n, t, esperado);
        comprobar_modificable(n, f->funcion.nombre, n->linea);
        if (!mismo_tipo(t, esperado))
            error_linea(n->linea, "%s es un %s, y %s lo modifica como un %s: tienen que ser del mismo tipo",
                        texto_de(n), texto_tipo(t).texto, f->funcion.nombre, texto_tipo(esperado).texto);
        return;
    }

    analizar_valor(s, n, esperado);
}

static TipoDato analizar_len(Semantico *s, Nodo *n)
{
    const ListaNodos *argumentos = &n->llamada.argumentos;

    if (argumentos->cantidad != 1 && argumentos->cantidad != 2)
        error_linea(n->linea, "len necesita un array y, si quieres, el numero de la dimension");
    TipoDato t = analizar(s, argumentos->elementos[0], SIN_TIPO);
    if (mismo_tipo(t, tipo_simple(TIPO_STR)) && argumentos->cantidad == 1)
        return tipo_simple(TIPO_I32);
    if (!es_array(t))
        error_linea(n->linea, "len solo vale para arrays y para un str");

    if (argumentos->cantidad == 2)
    {
        Nodo *dimension = argumentos->elementos[1];
        analizar(s, dimension, SIN_TIPO);
        if (dimension->clase != NODO_LITERAL || dimension->literal.clase != LIT_ENTERO)
            error_linea(n->linea, "la dimension de len tiene que ser un numero escrito: len(m, 1)");
        if (dimension->literal.entero >= t.forma.cantidad)
            error_linea(n->linea, "un %s no tiene dimension %llu: van de 0 a %zu", texto_tipo(t).texto,
                        (unsigned long long)dimension->literal.entero, t.forma.cantidad - 1);
    }
    return tipo_simple(TIPO_I32);
}

// Como un cast de C, sin mirar si cabe
static TipoDato analizar_casteo(Semantico *s, Nodo *n, TipoDato destino)
{
    const ListaNodos *argumentos = &n->llamada.argumentos;
    if (argumentos->cantidad != 1)
        error_linea(n->linea, "%s necesita un solo valor", n->llamada.nombre);

    Nodo *valor = argumentos->elementos[0];
    TipoDato t = analizar(s, valor, busca_tipo(valor) ? destino : SIN_TIPO);
    if (mismo_tipo(t, tipo_simple(TIPO_STR)))
        error_linea(n->linea, "%s convierte numeros, y aqui hay un str", n->llamada.nombre);
    comprobar_operable(valor, t);
    return destino;
}

static TipoDato analizar_a_str(Semantico *s, Nodo *n)
{
    TipoDato letras = { .base = TIPO_CHAR, .forma = { .cantidad = 1, .abierta = true } };
    if (n->llamada.argumentos.cantidad != 1)
        error_linea(n->linea, "a_str necesita un solo valor");
    analizar_valor_abierto(s, n->llamada.argumentos.elementos[0], letras);
    return tipo_simple(TIPO_STR);
}

static TipoDato analizar_llamada(Semantico *s, Nodo *n)
{
    const char *nombre = n->llamada.nombre;
    const ListaNodos *argumentos = &n->llamada.argumentos;

    if (iguales(nombre, "len"))
        return analizar_len(s, n);
    if (iguales(nombre, "a_str"))
        return analizar_a_str(s, n);
    if (tipo_casteo(nombre) != TIPO_NINGUNO)
        return analizar_casteo(s, n, tipo_simple(tipo_casteo(nombre)));
    if (iguales(nombre, "out") || iguales(nombre, "redim"))
        error_linea(n->linea, "%s no devuelve nada: no se puede usar como un valor", nombre);

    Nodo *f = buscar_declaracion(s->modulo, nombre);
    if (f == NULL)
        error_no_existe(s->modulo, "la funcion", nombre, n->linea);
    if (f->clase != NODO_FUNCION)
        error_linea(n->linea, "%s es un struct, no una funcion", nombre);
    if (f->modulo == 0 && iguales(nombre, "main"))
        error_linea(n->linea, "a main no se la puede llamar: lo hace el sistema al empezar");
    n->llamada.funcion = f;

    const ListaNodos *parametros = &f->funcion.parametros;
    if (argumentos->cantidad != parametros->cantidad)
        error_linea(n->linea, "%s tiene %zu parametros, y aqui se le pasan %zu",
                    nombre, parametros->cantidad, argumentos->cantidad);
    for (size_t i = 0; i < argumentos->cantidad; i++)
        analizar_argumento(s, argumentos->elementos[i], f, parametros->elementos[i]);
    return f->funcion.tipo_retorno;
}

// esperado: el tipo que hace falta, para inf y las listas
static TipoDato analizar(Semantico *s, Nodo *n, TipoDato esperado)
{
    switch (n->clase)
    {
    case NODO_LITERAL:
        n->tipo = analizar_literal(n, esperado);
        break;
    case NODO_VARIABLE:
        n->variable.declaracion = buscar_variable(s, n->variable.nombre);
        if (n->variable.declaracion == NULL)
            error_no_existe_variable(s->modulo, n->variable.nombre, n->linea);
        n->tipo = n->variable.declaracion->tipo;
        break;
    case NODO_INDICE:
        n->tipo = analizar_indice(s, n);
        break;
    case NODO_CAMPO:
        n->tipo = analizar_campo(s, n);
        break;
    case NODO_LISTA:
        if (n->lista.llaves)
            analizar_lista_struct(s, n, esperado);
        else
            analizar_lista_array(s, n, esperado);
        n->tipo = esperado;
        break;
    case NODO_LLAMADA:
        n->tipo = analizar_llamada(s, n);
        break;
    case NODO_UNARIO:
        n->tipo = analizar_unario(s, n, esperado);
        break;
    case NODO_BINARIO:
        n->tipo = analizar_binario(s, n, esperado);
        break;
    default:
        error_linea(n->linea, "%s no es una expresion", nombre_clase_nodo(n->clase));
    }
    return n->tipo;
}

// OUT

static void agregar_trozo(ListaNodos *lista, const char *inicio, const char *fin, int linea)
{
    if (inicio == fin)
        return;
    Nodo *n = ast_nuevo_nodo(NODO_LITERAL, linea);
    n->literal.clase = LIT_STR;
    n->literal.texto = ast_copiar_texto(inicio, (size_t)(fin - inicio));
    n->tipo = tipo_simple(TIPO_STR);
    lista_agregar(lista, n);
}

// "a {x}" -> "a ", x
static void trocear_texto(Semantico *s, ListaNodos *lista, const char *texto, int linea)
{
    const char *inicio = texto;
    const char *p = texto;

    while (*p != '\0')
    {
        if (*p == '\\')
        {
            p += 2;
        }
        else if ((*p == '{' && p[1] == '{') || (*p == '}' && p[1] == '}'))
        {
            agregar_trozo(lista, inicio, p + 1, linea);
            p += 2;
            inicio = p;
        }
        else if (*p == '}')
        {
            error_linea(linea, "hay un } sin su { (para escribir una llave, }})");
        }
        else if (*p == '{')
        {
            const char *cierre = strchr(p, '}');
            if (cierre == NULL)
                error_linea(linea, "falta el } en el texto (para escribir una llave, {{)");

            agregar_trozo(lista, inicio, p, linea);
            lista_agregar(lista, parser_expresion(p + 1, (size_t)(cierre - p) - 1, linea));
            analizar_valor(s, lista->elementos[lista->cantidad - 1], SIN_TIPO);
            p = cierre + 1;
            inicio = p;
        }
        else
        {
            p++;
        }
    }
    agregar_trozo(lista, inicio, p, linea);
}

static void analizar_out(Semantico *s, Nodo *n)
{
    ListaNodos nuevos = {0};
    ListaNodos *argumentos = &n->llamada.argumentos;

    for (size_t i = 0; i < argumentos->cantidad; i++)
    {
        Nodo *argumento = argumentos->elementos[i];
        if (argumento->clase == NODO_LITERAL && argumento->literal.clase == LIT_STR)
        {
            trocear_texto(s, &nuevos, argumento->literal.texto, argumento->linea);
            ast_liberar(argumento);
        }
        else
        {
            analizar_valor(s, argumento, SIN_TIPO);
            lista_agregar(&nuevos, argumento);
        }
    }
    free(argumentos->elementos);
    *argumentos = nuevos;
}

// REDIM

static void analizar_redim(Semantico *s, Nodo *n)
{
    const ListaNodos *argumentos = &n->llamada.argumentos;
    if (argumentos->cantidad != 2)
        error_linea(n->linea, "redim necesita un array y sus tamanos: redim(v, [3, 2])");

    Nodo *array = argumentos->elementos[0];
    TipoDato t = analizar(s, array, SIN_TIPO);
    if (!es_array(t))
        error_linea(n->linea, "redim solo vale para arrays");
    if (!t.forma.abierta)
    {
        TipoDato abierto = tipo_elemento(t);
        abierto.forma.cantidad = t.forma.cantidad;
        abierto.forma.abierta = true;
        error_linea(n->linea, "%s es un %s, que no puede cambiar de tamano: declaralo como %s",
                    texto_de(array), texto_tipo(t).texto, texto_tipo(abierto).texto);
    }

    comprobar_modificable(array, NULL, n->linea);

    Nodo *tamanos = argumentos->elementos[1];
    if (tamanos->clase != NODO_LISTA || tamanos->lista.llaves)
        error_linea(n->linea, "los tamanos de redim van en una lista: redim(v, [3, 2])");
    if (tamanos->lista.elementos.cantidad != t.forma.cantidad)
        error_linea(n->linea, "%s es un %s: redim necesita %zu tamanos, y aqui hay %zu", texto_de(array),
                    texto_tipo(t).texto, t.forma.cantidad, tamanos->lista.elementos.cantidad);
    for (size_t i = 0; i < t.forma.cantidad; i++)
    {
        Nodo *tamano = tamanos->lista.elementos.elementos[i];
        Entero valor;
        analizar_operando(s, tamano, SIN_TIPO);
        if (!es_entero(tamano->tipo))
            error_linea(n->linea, "el tamano de un array tiene que ser un numero entero");
        if (valor_constante(tamano, &valor) && (valor < 0 || valor > INT32_MAX))
            error_linea(n->linea, "un array no puede medir %s", valor < 0 ? "menos de 0" : "tanto");
    }
}

// SENTENCIAS

static void analizar_sentencia(Semantico *s, Nodo *n);

static void analizar_bloque(Semantico *s, Nodo *bloque)
{
    size_t antes = s->cantidad;
    for (size_t i = 0; i < bloque->bloque.sentencias.cantidad; i++)
        analizar_sentencia(s, bloque->bloque.sentencias.elementos[i]);
    s->cantidad = antes;
}

static void analizar_declaracion(Semantico *s, Nodo *n)
{
    Nodo *valor = n->decl_var.valor;

    if (n->decl_var.tipo.base != TIPO_NINGUNO)
    {
        resolver_tipo(s, &n->decl_var.tipo, n->linea);
        n->tipo = n->decl_var.tipo;
        if (valor != NULL && n->tipo.forma.abierta)
            analizar_valor_abierto(s, valor, n->tipo);
        else if (valor != NULL)
            analizar_valor(s, valor, n->tipo);
    }
    else
    {
        n->tipo = analizar(s, valor, SIN_TIPO);
        if (n->tipo.base == TIPO_VOID)
            comprobar_compatible(valor, n->tipo, SIN_TIPO);
    }
    if (n->decl_var.constante)
        mirar_const(s, n);
    // En u8 x = x + 1, x todavia no existe
    agregar_variable(s, n);
}

static void analizar_asignacion(Semantico *s, Nodo *n)
{
    Nodo *lugar = n->asignacion.lugar;
    Nodo *valor = n->asignacion.valor;
    TipoDato t = analizar(s, lugar, SIN_TIPO);
    comprobar_modificable(lugar, NULL, n->linea);

    if (n->asignacion.operador == OP_ASIGNAR)
    {
        if (t.forma.abierta)
            analizar_valor_abierto(s, valor, t);
        else
            analizar_valor(s, valor, t);
        return;
    }

    comprobar_operable(lugar, t);
    analizar_operando(s, valor, t);
    if (n->asignacion.operador == OP_DIV_ASIGNAR)
        comprobar_division(valor, tipo_simple(tipo_aritmetico(t.base, valor->tipo.base)));
}

static void analizar_for(Semantico *s, Nodo *n)
{
    size_t antes = s->cantidad;

    if (n->for_.tipo != TIPO_NINGUNO)
    {
        n->tipo = tipo_simple(n->for_.tipo);
        if (es_entero(n->tipo))
        {
            analizar_valor(s, n->for_.desde, n->tipo);
            analizar_valor(s, n->for_.hasta, n->tipo);
        }
    }
    else
    {
        analizar_pareja(s, n->for_.desde, n->for_.hasta);
        n->tipo = tipo_simple(tipo_aritmetico(n->for_.desde->tipo.base, n->for_.hasta->tipo.base));
    }
    if (!es_entero(n->tipo))
        error_linea(n->linea, "un for cuenta con enteros, y %s es un %s", n->for_.nombre, texto_tipo(n->tipo).texto);

    agregar_variable(s, n);
    s->bucles++;
    analizar_bloque(s, n->for_.cuerpo);
    s->bucles--;
    s->cantidad = antes;
}

static void analizar_ret(Semantico *s, Nodo *n)
{
    TipoDato tipo = s->funcion->funcion.tipo_retorno;

    if (tipo.base == TIPO_VOID && n->ret.valor != NULL)
        error_linea(n->linea, "una funcion void no puede devolver un valor");
    if (tipo.base != TIPO_VOID && n->ret.valor == NULL)
        error_linea(n->linea, "falta el valor: la funcion devuelve un %s", texto_tipo(tipo).texto);
    if (n->ret.valor != NULL && tipo.forma.abierta)
        analizar_valor_abierto(s, n->ret.valor, tipo);
    else if (n->ret.valor != NULL)
        analizar_valor(s, n->ret.valor, tipo);
}

static void analizar_sentencia(Semantico *s, Nodo *n)
{
    switch (n->clase)
    {
    case NODO_DECL_VAR:
        analizar_declaracion(s, n);
        break;

    case NODO_ASIGNACION:
        analizar_asignacion(s, n);
        break;

    case NODO_INCREMENTO:
    {
        Nodo *lugar = n->incremento.lugar;
        TipoDato t = analizar(s, lugar, SIN_TIPO);
        comprobar_modificable(lugar, NULL, n->linea);
        comprobar_operable(lugar, t);
        if (!es_entero(t))
            error_linea(n->linea, "%s solo vale para enteros, y %s es un %s",
                        simbolo_operador(n->incremento.operador), texto_de(lugar), texto_tipo(t).texto);
        break;
    }

    case NODO_LLAMADA:
        if (iguales(n->llamada.nombre, "out"))
            analizar_out(s, n);
        else if (iguales(n->llamada.nombre, "redim"))
            analizar_redim(s, n);
        else
            analizar(s, n, SIN_TIPO);
        break;

    case NODO_IF:
        analizar_valor(s, n->if_.condicion, SIN_TIPO);
        comprobar_condicion(n->if_.condicion, "la condicion");
        analizar_bloque(s, n->if_.entonces);
        if (n->if_.si_no != NULL && n->if_.si_no->clase == NODO_IF)
            analizar_sentencia(s, n->if_.si_no);
        else if (n->if_.si_no != NULL)
            analizar_bloque(s, n->if_.si_no);
        break;

    case NODO_WHILE:
        analizar_valor(s, n->while_.condicion, SIN_TIPO);
        comprobar_condicion(n->while_.condicion, "la condicion");
        s->bucles++;
        analizar_bloque(s, n->while_.cuerpo);
        s->bucles--;
        break;

    case NODO_FOR:
        analizar_for(s, n);
        break;

    case NODO_RET:
        analizar_ret(s, n);
        break;

    case NODO_BREAK:
    case NODO_CONTINUE:
        if (s->bucles == 0)
            error_linea(n->linea, "%s solo puede estar dentro de un while o un for",
                        n->clase == NODO_BREAK ? "break" : "continue");
        break;

    default:
        error_linea(n->linea, "%s no es una sentencia", nombre_clase_nodo(n->clase));
    }
}

// RET

static bool tiene_break(const Nodo *n)
{
    if (n == NULL)
        return false;
    if (n->clase == NODO_BREAK)
        return true;
    if (n->clase == NODO_IF)
        return tiene_break(n->if_.entonces) || tiene_break(n->if_.si_no);
    if (n->clase == NODO_BLOQUE)
        for (size_t i = 0; i < n->bloque.sentencias.cantidad; i++)
            if (tiene_break(n->bloque.sentencias.elementos[i]))
                return true;
    return false;
}

static bool siempre_devuelve(const Nodo *n)
{
    if (n == NULL)
        return false;
    switch (n->clase)
    {
    case NODO_RET:
        return true;
    case NODO_IF:
        return siempre_devuelve(n->if_.entonces) && siempre_devuelve(n->if_.si_no);
    case NODO_WHILE:
        return n->while_.condicion->clase == NODO_LITERAL && n->while_.condicion->literal.clase == LIT_BOOL &&
               n->while_.condicion->literal.booleano && !tiene_break(n->while_.cuerpo);
    case NODO_BLOQUE:
        for (size_t i = 0; i < n->bloque.sentencias.cantidad; i++)
            if (siempre_devuelve(n->bloque.sentencias.elementos[i]))
                return true;
        return false;
    default:
        return false;
    }
}

// CAMBIOS DE TAMANO

// redim mueve los datos: nadie mas puede estar usando el array
typedef void (*Visita)(const Nodo *n, void *datos);

static void recorrer(const Nodo *n, Visita visita, void *datos);

static void recorrer_lista(const ListaNodos *lista, Visita visita, void *datos)
{
    for (size_t i = 0; i < lista->cantidad; i++)
        recorrer(lista->elementos[i], visita, datos);
}

static void recorrer(const Nodo *n, Visita visita, void *datos)
{
    if (n == NULL)
        return;
    visita(n, datos);

    switch (n->clase)
    {
    case NODO_BLOQUE:
        recorrer_lista(&n->bloque.sentencias, visita, datos);
        break;
    case NODO_DECL_VAR:
        recorrer(n->decl_var.valor, visita, datos);
        break;
    case NODO_ASIGNACION:
        recorrer(n->asignacion.lugar, visita, datos);
        recorrer(n->asignacion.valor, visita, datos);
        break;
    case NODO_INCREMENTO:
        recorrer(n->incremento.lugar, visita, datos);
        break;
    case NODO_IF:
        recorrer(n->if_.condicion, visita, datos);
        recorrer(n->if_.entonces, visita, datos);
        recorrer(n->if_.si_no, visita, datos);
        break;
    case NODO_WHILE:
        recorrer(n->while_.condicion, visita, datos);
        recorrer(n->while_.cuerpo, visita, datos);
        break;
    case NODO_FOR:
        recorrer(n->for_.desde, visita, datos);
        recorrer(n->for_.hasta, visita, datos);
        recorrer(n->for_.cuerpo, visita, datos);
        break;
    case NODO_RET:
        recorrer(n->ret.valor, visita, datos);
        break;
    case NODO_LLAMADA:
        recorrer_lista(&n->llamada.argumentos, visita, datos);
        break;
    case NODO_UNARIO:
        recorrer(n->unario.operando, visita, datos);
        break;
    case NODO_BINARIO:
        recorrer(n->binario.izquierda, visita, datos);
        recorrer(n->binario.derecha, visita, datos);
        break;
    case NODO_INDICE:
        recorrer(n->indice.array, visita, datos);
        recorrer_lista(&n->indice.indices, visita, datos);
        break;
    case NODO_LISTA:
        recorrer_lista(&n->lista.elementos, visita, datos);
        break;
    case NODO_CAMPO:
        recorrer(n->campo.objeto, visita, datos);
        break;
    default:
        break;
    }
}

typedef struct {
    const Nodo *array;
    size_t      usos;
    bool        cambia;
    bool        indirecto;
    const Nodo *sentencia;
} Busqueda;

static bool es_el_array(const Nodo *n, const Nodo *array)
{
    return n->clase == NODO_VARIABLE && n->variable.declaracion == array;
}

static void visitar_uso(const Nodo *n, void *datos)
{
    Busqueda *b = datos;
    b->usos += es_el_array(n, b->array);
}

static size_t contar_usos(const Nodo *n, const Nodo *array)
{
    Busqueda b = { .array = array };
    recorrer(n, visitar_uso, &b);
    return b.usos;
}

static void visitar_cambio(const Nodo *n, void *datos)
{
    Busqueda *b = datos;
    visitar_uso(n, datos);

    if (n->clase == NODO_ASIGNACION && n->asignacion.lugar->tipo.forma.abierta)
        b->cambia = b->cambia || es_el_array(n->asignacion.lugar, b->array);
    if (n->clase != NODO_LLAMADA)
        return;

    const ListaNodos *argumentos = &n->llamada.argumentos;
    const Nodo *f = n->llamada.funcion;
    if (f == NULL)
    {
        b->cambia = b->cambia || (iguales(n->llamada.nombre, "redim") &&
                                  es_el_array(argumentos->elementos[0], b->array));
        return;
    }
    b->cambia = b->cambia || f->funcion.redimensiona;
    b->indirecto = b->indirecto || f->funcion.la_usa;
    for (size_t i = 0; i < argumentos->cantidad; i++)
        if (f->funcion.parametros.elementos[i]->parametro.redimensiona &&
            es_el_array(argumentos->elementos[i], b->array))
            b->cambia = true;
}

static Busqueda buscar_cambios(const Nodo *n, const Nodo *array)
{
    Busqueda b = { .array = array };
    recorrer(n, visitar_cambio, &b);
    return b;
}

// parametro es NULL si es una global
static void comprobar_usos(const Nodo *n, const Nodo *parametro, const Nodo *array, const Nodo *sentencia)
{
    const Nodo *f = n->llamada.funcion;
    const char *nombre = nombre_variable(array);
    size_t dentro = 0;

    for (size_t i = 0; i < n->llamada.argumentos.cantidad; i++)
    {
        const Nodo *p = f->funcion.parametros.elementos[i];
        size_t usos = contar_usos(n->llamada.argumentos.elementos[i], array);
        bool valor_suelto = !p->parametro.modificable && !es_array(p->tipo) && !es_struct(p->tipo);
        if (usos > 0 && p != parametro && !valor_suelto)
            error_linea(n->linea, parametro == NULL
                            ? "%s le cambia el tamano a la global %s: no se le puede pasar como parametro"
                            : "%s le cambia el tamano a %s: no se le puede pasar tambien en otro parametro",
                        f->funcion.nombre, nombre);
        dentro += usos;
    }
    if (contar_usos(sentencia, array) > dentro)
        error_linea(n->linea, "aqui se usa %s y se llama a %s, que le cambia el tamano: hazlo en dos sentencias",
                    nombre, f->funcion.nombre);
}

static void visitar_llamada(const Nodo *n, void *datos)
{
    const Busqueda *b = datos;
    if (n->clase != NODO_LLAMADA || n->llamada.funcion == NULL)
        return;

    const Nodo *f = n->llamada.funcion;
    for (size_t i = 0; i < n->llamada.argumentos.cantidad; i++)
    {
        const Nodo *argumento = n->llamada.argumentos.elementos[i];
        const Nodo *p = f->funcion.parametros.elementos[i];
        if (!p->parametro.redimensiona)
            continue;
        if (argumento->clase != NODO_VARIABLE || !argumento->tipo.forma.abierta)
            error_linea(n->linea, "%s le cambia el tamano a %s: hay que pasarle una variable declarada como %s",
                        f->funcion.nombre, p->parametro.nombre, texto_tipo(p->tipo).texto);
        comprobar_usos(n, p, argumento->variable.declaracion, b->sentencia);
    }
}

static void visitar_llamada_global(const Nodo *n, void *datos)
{
    const Busqueda *b = datos;
    if (n->clase != NODO_LLAMADA || n->llamada.funcion == NULL)
        return;

    const Nodo *f = n->llamada.funcion;
    if (f->funcion.redimensiona)
        comprobar_usos(n, NULL, b->array, b->sentencia);
    for (size_t i = 0; f->funcion.la_usa && i < n->llamada.argumentos.cantidad; i++)
        if (f->funcion.parametros.elementos[i]->parametro.redimensiona &&
            es_el_array(n->llamada.argumentos.elementos[i], b->array))
            error_linea(n->linea, "%s ya usa la global %s por su nombre, y le cambia el tamano: "
                                  "no se le puede pasar como parametro",
                        f->funcion.nombre, b->array->decl_var.nombre);
}

static void por_sentencias(const Nodo *n, Visita visita, const Nodo *array)
{
    if (n == NULL)
        return;
    switch (n->clase)
    {
    case NODO_BLOQUE:
        for (size_t i = 0; i < n->bloque.sentencias.cantidad; i++)
            por_sentencias(n->bloque.sentencias.elementos[i], visita, array);
        return;
    case NODO_IF:
        por_sentencias(n->if_.condicion, visita, array);
        por_sentencias(n->if_.entonces, visita, array);
        por_sentencias(n->if_.si_no, visita, array);
        return;
    case NODO_WHILE:
        por_sentencias(n->while_.condicion, visita, array);
        por_sentencias(n->while_.cuerpo, visita, array);
        return;
    case NODO_FOR:
        por_sentencias(n->for_.desde, visita, array);
        por_sentencias(n->for_.hasta, visita, array);
        por_sentencias(n->for_.cuerpo, visita, array);
        return;
    default:
    {
        Busqueda b = { .array = array, .sentencia = n };
        recorrer(n, visita, &b);
    }
    }
}

typedef struct { size_t modulo, declaracion; } Recorrido;

static Nodo *siguiente(const Modulos *modulos, Recorrido *r)
{
    for (; r->modulo < modulos->cantidad; r->modulo++, r->declaracion = 0)
    {
        const Modulo *m = modulos->elementos[r->modulo];
        errores_fichero(m->nombre);
        if (r->declaracion < m->programa->programa.declaraciones.cantidad)
            return m->programa->programa.declaraciones.elementos[r->declaracion++];
    }
    return NULL;
}

static void comprobar_sentencias(const Modulos *modulos, Visita visita, const Nodo *array)
{
    Nodo *n;
    for (Recorrido r = {0}; (n = siguiente(modulos, &r)) != NULL; )
        por_sentencias(n->clase == NODO_FUNCION ? n->funcion.cuerpo : n, visita, array);
}

// Se repite hasta que no salga ninguno nuevo
static void marcar_parametros(const Modulos *modulos)
{
    bool cambios = true;
    while (cambios)
    {
        cambios = false;
        Nodo *f;
        for (Recorrido r = {0}; (f = siguiente(modulos, &r)) != NULL; )
        {
            for (size_t i = 0; f->clase == NODO_FUNCION && i < f->funcion.parametros.cantidad; i++)
            {
                Nodo *p = f->funcion.parametros.elementos[i];
                if (p->parametro.modificable && p->tipo.forma.abierta && !p->parametro.redimensiona &&
                    buscar_cambios(f->funcion.cuerpo, p).cambia)
                {
                    p->parametro.redimensiona = true;
                    cambios = true;
                }
            }
        }
    }
}

static void marcar_funciones(const Modulos *modulos, const Nodo *global)
{
    Nodo *f;
    for (Recorrido r = {0}; (f = siguiente(modulos, &r)) != NULL; )
        if (f->clase == NODO_FUNCION)
            f->funcion.redimensiona = f->funcion.la_usa = false;

    bool cambios = true;
    while (cambios)
    {
        cambios = false;
        for (Recorrido r = {0}; (f = siguiente(modulos, &r)) != NULL; )
        {
            if (f->clase != NODO_FUNCION || (f->funcion.redimensiona && f->funcion.la_usa))
                continue;
            Busqueda b = buscar_cambios(f->funcion.cuerpo, global);
            bool la_usa = b.usos > 0 || b.indirecto;
            cambios = cambios || b.cambia != f->funcion.redimensiona || la_usa != f->funcion.la_usa;
            f->funcion.redimensiona = b.cambia;
            f->funcion.la_usa = la_usa;
        }
    }
}

static void comprobar_tamanos(const Modulos *modulos)
{
    marcar_parametros(modulos);
    comprobar_sentencias(modulos, visitar_llamada, NULL);

    Nodo *global;
    for (Recorrido r = {0}; (global = siguiente(modulos, &r)) != NULL; )
    {
        if (global->clase != NODO_DECL_VAR || !global->tipo.forma.abierta)
            continue;
        marcar_funciones(modulos, global);
        comprobar_sentencias(modulos, visitar_llamada_global, global);
    }
}

// FICHEROS

static void analizar_funcion(Semantico *s, Nodo *f)
{
    size_t antes = s->cantidad;
    s->funcion = f;
    s->bucles = 0;

    for (size_t i = 0; i < f->funcion.parametros.cantidad; i++)
        agregar_variable(s, f->funcion.parametros.elementos[i]);
    analizar_bloque(s, f->funcion.cuerpo);
    s->cantidad = antes;

    TipoDato tipo = f->funcion.tipo_retorno;
    if (tipo.base != TIPO_VOID && !siempre_devuelve(f->funcion.cuerpo))
        error_linea(f->linea, "%s puede acabar sin un ret, y tiene que devolver un %s",
                    f->funcion.nombre, texto_tipo(tipo).texto);
}

static void comprobar_nombres(const Modulo *m)
{
    const ListaNodos *declaraciones = &m->programa->programa.declaraciones;
    const ListaNodos *exports = &m->programa->programa.exports;
    const ListaNodos *imports = &m->programa->programa.imports;

    for (size_t i = 0; i < declaraciones->cantidad; i++)
    {
        const Nodo *n = declaraciones->elementos[i];
        const char *nombre = nombre_declaracion(n);
        if (nombre == NULL)
            continue;
        if (es_del_lenguaje(nombre))
            error_linea(n->linea, "%s es una funcion del lenguaje: usa otro nombre", nombre);
        if (buscar_propia(m, nombre) != n)
            error_linea(n->linea, "ya hay una funcion o un struct que se llama %s", nombre);
        for (size_t j = 0; j < m->cantidad_imports; j++)
            if (exporta(m->imports[j], nombre))
                error_linea(n->linea, "%s ya viene del import \"%s\"", nombre, m->imports[j]->nombre);
    }

    for (size_t i = 0; i < exports->cantidad; i++)
    {
        const char *nombre = exports->elementos[i]->export.nombre;
        if (iguales(nombre, "main"))
            error_linea(exports->elementos[i]->linea, "main no se puede exportar");
        const Nodo *propia = buscar_propia(m, nombre), *global = buscar_global(m, nombre);
        if (propia == NULL && global == NULL)
            error_linea(exports->elementos[i]->linea,
                        "export: en este fichero no hay ninguna funcion, struct ni const que se llame %s", nombre);
        if (propia == NULL && !es_const(global))
            error_linea(exports->elementos[i]->linea, "%s no es const: no se puede exportar", nombre);
        if (propia != NULL && global != NULL && es_const(global))
            error_linea(exports->elementos[i]->linea, "export: en este fichero hay dos cosas que se llaman %s", nombre);
    }

    for (size_t i = 0; i < m->cantidad_imports; i++)
    {
        const ListaNodos *suyos = &m->imports[i]->programa->programa.exports;
        for (size_t j = 0; j < i; j++)
            for (size_t k = 0; k < suyos->cantidad; k++)
                if (exporta(m->imports[j], suyos->elementos[k]->export.nombre))
                    error_linea(imports->elementos[i]->linea,
                                "%s viene de dos import: \"%s\" y \"%s\"", suyos->elementos[k]->export.nombre,
                                m->imports[j]->nombre, m->imports[i]->nombre);
    }
}

// Un struct no puede contenerse a si mismo
static void comprobar_ciclo(Nodo *n)
{
    enum { SIN_MIRAR, MIRANDO, MIRADO };

    if (n->struct_.estado == MIRADO)
        return;
    if (n->struct_.estado == MIRANDO)
        error_linea(n->linea, "el struct %s se contiene a si mismo", n->struct_.nombre);

    n->struct_.estado = MIRANDO;
    for (size_t i = 0; i < n->struct_.miembros.cantidad; i++)
    {
        Nodo *dentro = n->struct_.miembros.elementos[i]->miembro.tipo.definicion;
        if (dentro != NULL)
            comprobar_ciclo(dentro);
    }
    n->struct_.estado = MIRADO;
}

// Antes que nada: se pueden usar antes de declararlos
static void resolver_cabeceras(const Semantico *s)
{
    const ListaNodos *declaraciones = &s->modulo->programa->programa.declaraciones;

    for (size_t i = 0; i < declaraciones->cantidad; i++)
    {
        Nodo *n = declaraciones->elementos[i];
        n->modulo = s->modulo->numero;
        if (n->clase == NODO_STRUCT)
        {
            const ListaNodos *miembros = &n->struct_.miembros;
            for (size_t j = 0; j < miembros->cantidad; j++)
            {
                Nodo *miembro = miembros->elementos[j];
                for (size_t k = 0; k < j; k++)
                    if (iguales(miembros->elementos[k]->miembro.nombre, miembro->miembro.nombre))
                        error_linea(miembro->linea, "el struct %s tiene dos campos que se llaman %s",
                                    n->struct_.nombre, miembro->miembro.nombre);
                resolver_tipo(s, &miembro->miembro.tipo, miembro->linea);
            }
        }
        else if (n->clase == NODO_FUNCION)
        {
            resolver_tipo(s, &n->funcion.tipo_retorno, n->linea);
            for (size_t j = 0; j < n->funcion.parametros.cantidad; j++)
            {
                Nodo *p = n->funcion.parametros.elementos[j];
                resolver_tipo(s, &p->parametro.tipo, p->linea);
                p->tipo = p->parametro.tipo;
            }
        }
    }
    for (size_t i = 0; i < declaraciones->cantidad; i++)
        if (declaraciones->elementos[i]->clase == NODO_STRUCT)
            comprobar_ciclo(declaraciones->elementos[i]);
}

static void comprobar_main(const Modulo *principal)
{
    const Nodo *n = buscar_propia(principal, "main");
    if (n == NULL)
        error_linea(principal->programa->linea, "falta la funcion i32 main()");

    bool bien = n->clase == NODO_FUNCION && mismo_tipo(n->funcion.tipo_retorno, tipo_simple(TIPO_I32));
    if (bien && n->funcion.parametros.cantidad > 0)
    {
        TipoDato textos = { .base = TIPO_STR, .forma = { .cantidad = 1, .abierta = true } };
        const ListaNodos *parametros = &n->funcion.parametros;
        bien = parametros->cantidad == 2 &&
               mismo_tipo(parametros->elementos[0]->tipo, tipo_simple(TIPO_I32)) &&
               mismo_tipo(parametros->elementos[1]->tipo, textos) &&
               !parametros->elementos[0]->parametro.modificable && !parametros->elementos[1]->parametro.modificable;
    }
    if (!bien)
        error_linea(n->linea, "main tiene que ser i32 main() o i32 main(i32 argc, str[] argv)");
}

static void agregar_importadas(Semantico *s)
{
    for (size_t i = 0; i < s->modulo->cantidad_imports; i++)
    {
        const Modulo *m = s->modulo->imports[i];
        const ListaNodos *exports = &m->programa->programa.exports;
        for (size_t j = 0; j < exports->cantidad; j++)
        {
            Nodo *n = buscar_global(m, exports->elementos[j]->export.nombre);
            if (n != NULL && es_const(n) && buscar_variable(s, n->decl_var.nombre) != n)
                agregar_variable(s, n);
        }
    }
}

void semantico_main(Modulos *modulos)
{
    Semantico s = {0};

    for (size_t i = 0; i < modulos->cantidad; i++)
    {
        s.modulo = modulos->elementos[i];
        errores_fichero(s.modulo->nombre);
        const ListaNodos *declaraciones = &s.modulo->programa->programa.declaraciones;

        s.cantidad = 0;
        comprobar_nombres(s.modulo);
        agregar_importadas(&s);
        resolver_cabeceras(&s);

        // En orden: una global solo ve las de antes
        for (size_t j = 0; j < declaraciones->cantidad; j++)
        {
            if (declaraciones->elementos[j]->clase == NODO_DECL_VAR)
            {
                declaraciones->elementos[j]->decl_var.global = true;
                analizar_declaracion(&s, declaraciones->elementos[j]);
            }
        }
        for (size_t j = 0; j < declaraciones->cantidad; j++)
            if (declaraciones->elementos[j]->clase == NODO_FUNCION)
                analizar_funcion(&s, declaraciones->elementos[j]);
        if (s.modulo->numero == 0)
            comprobar_main(s.modulo);
    }

    comprobar_tamanos(modulos);

    errores_fichero(NULL);
    free(s.variables);
}
