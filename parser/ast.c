#include "ast.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

static void liberar_lista(ListaNodos *lista)
{
    for (size_t i = 0; i < lista->cantidad; i++)
        ast_liberar(lista->elementos[i]);

    free(lista->elementos);
    lista->elementos = NULL;
    lista->cantidad  = 0;
    lista->capacidad = 0;
}

static void liberar_tipo(TipoDato *tipo)
{
    free(tipo->nombre);
    ast_liberar(tipo->medidas);
}

void ast_liberar(Nodo *nodo)
{
    if (nodo == NULL)
        return;

    switch (nodo->clase)
    {
    case NODO_PROGRAMA:
        liberar_lista(&nodo->programa.imports);
        liberar_lista(&nodo->programa.declaraciones);
        liberar_lista(&nodo->programa.exports);
        break;

    case NODO_IMPORT:
        free(nodo->import.ruta);
        break;

    case NODO_FUNCION:
        free(nodo->funcion.nombre);
        liberar_tipo(&nodo->funcion.tipo_retorno);
        liberar_lista(&nodo->funcion.parametros);
        ast_liberar(nodo->funcion.cuerpo);
        break;

    case NODO_PARAMETRO:
        free(nodo->parametro.nombre);
        liberar_tipo(&nodo->parametro.tipo);
        break;

    case NODO_BLOQUE:
        liberar_lista(&nodo->bloque.sentencias);
        break;

    case NODO_DECL_VAR:
        free(nodo->decl_var.nombre);
        liberar_tipo(&nodo->decl_var.tipo);
        ast_liberar(nodo->decl_var.valor);
        break;

    case NODO_ASIGNACION:
        ast_liberar(nodo->asignacion.lugar);
        ast_liberar(nodo->asignacion.valor);
        break;

    case NODO_INCREMENTO:
        ast_liberar(nodo->incremento.lugar);
        break;

    case NODO_IF:
        ast_liberar(nodo->if_.condicion);
        ast_liberar(nodo->if_.entonces);
        ast_liberar(nodo->if_.si_no);
        break;

    case NODO_WHILE:
        ast_liberar(nodo->while_.condicion);
        ast_liberar(nodo->while_.cuerpo);
        break;

    case NODO_FOR:
        free(nodo->for_.nombre);
        ast_liberar(nodo->for_.desde);
        ast_liberar(nodo->for_.hasta);
        ast_liberar(nodo->for_.cuerpo);
        break;

    case NODO_RET:
        ast_liberar(nodo->ret.valor);
        break;

    case NODO_BREAK:
    case NODO_CONTINUE:
        break;

    case NODO_LITERAL:
        // Los demas literales no tienen puntero
        if (nodo->literal.clase == LIT_DECIMAL || nodo->literal.clase == LIT_STR)
            free(nodo->literal.texto);
        break;

    case NODO_VARIABLE:
        free(nodo->variable.nombre);
        break;

    case NODO_LLAMADA:
        free(nodo->llamada.nombre);
        liberar_lista(&nodo->llamada.argumentos);
        break;

    case NODO_UNARIO:
        ast_liberar(nodo->unario.operando);
        break;

    case NODO_BINARIO:
        ast_liberar(nodo->binario.izquierda);
        ast_liberar(nodo->binario.derecha);
        break;

    case NODO_INDICE:
        ast_liberar(nodo->indice.array);
        liberar_lista(&nodo->indice.indices);
        break;

    case NODO_LISTA:
        liberar_lista(&nodo->lista.elementos);
        break;

    case NODO_CAMPO:
        ast_liberar(nodo->campo.objeto);
        free(nodo->campo.nombre);
        break;

    case NODO_STRUCT:
        free(nodo->struct_.nombre);
        liberar_lista(&nodo->struct_.miembros);
        break;

    case NODO_MIEMBRO:
        free(nodo->miembro.nombre);
        liberar_tipo(&nodo->miembro.tipo);
        break;

    case NODO_EXPORT:
        free(nodo->export.nombre);
        break;
    }

    free(nodo);
}

void lista_agregar(ListaNodos *lista, Nodo *nodo)
{
    if (lista->cantidad == lista->capacidad)
    {
        size_t nueva_capacidad;
        if (lista->capacidad == 0)
            nueva_capacidad = 4;
        else
            nueva_capacidad = lista->capacidad * 2;

        Nodo **nuevos = realloc(lista->elementos,
                                nueva_capacidad * sizeof *lista->elementos);
        if (nuevos == NULL)
        {
            fprintf(stderr, "*A* fallado un realloc haciendo crecer una lista\n");
            exit(EXIT_FAILURE);
        }

        lista->elementos = nuevos;
        lista->capacidad = nueva_capacidad;
    }

    lista->elementos[lista->cantidad] = nodo;
    lista->cantidad++;
}

char *ast_copiar_texto(const char *texto, size_t longitud)
{
    char* texto_nuevo = calloc(1, longitud + 1);
    if(texto_nuevo == NULL)
    {
        fprintf(stderr, "*A* fallado un calloc copiando un texto\n");
        exit(EXIT_FAILURE);
    }

    for (size_t i = 0; i < longitud; i++)
    {
        texto_nuevo[i] = texto[i];
    }

    return texto_nuevo;
}

Nodo *ast_nuevo_nodo(ClaseNodo clase, int linea)
{
    Nodo* ret = calloc(1, sizeof(Nodo));
    if (ret == NULL)
    {
        fprintf(stderr, "*A* fallado un calloc creando un nodo\n");
        exit(1);
    }
    ret->clase = clase;
    ret->linea = linea;

    return ret;
}

#define COMO_TEXTO(valor, texto) texto,
static const char *const TEXTOS_CLASES[]     = { LISTA_CLASES_NODO(COMO_TEXTO) };
static const char *const TEXTOS_TIPOS[]      = { LISTA_TIPOS(COMO_TEXTO) };
static const char *const TEXTOS_OPERADORES[] = { LISTA_OPERADORES(COMO_TEXTO) };
static const char *const TEXTOS_LITERALES[]  = { LISTA_CLASES_LITERAL(COMO_TEXTO) };
#undef COMO_TEXTO

const char *nombre_clase_nodo(ClaseNodo clase)       { return TEXTOS_CLASES[clase]; }
const char *nombre_tipo(Tipo tipo)                   { return TEXTOS_TIPOS[tipo]; }
const char *simbolo_operador(Operador operador)      { return TEXTOS_OPERADORES[operador]; }
const char *nombre_clase_literal(ClaseLiteral clase) { return TEXTOS_LITERALES[clase]; }

static void imprimir_nodo(const Nodo *nodo, int nivel, const char *hueco);
static void imprimir_hijo(const Nodo *hijo, int nivel, const char *hueco);

static const char *texto_o_falta(const char *texto)
{
    return texto != NULL ? texto : "(falta)";
}

static void imprimir_medida(const Nodo *n)
{
    switch (n->clase)
    {
    case NODO_VARIABLE:
        printf("%s", texto_o_falta(n->variable.nombre));
        break;
    case NODO_UNARIO:
        printf("%s", simbolo_operador(n->unario.operador));
        imprimir_medida(n->unario.operando);
        break;
    case NODO_BINARIO:
        printf("(");
        imprimir_medida(n->binario.izquierda);
        printf(" %s ", simbolo_operador(n->binario.operador));
        imprimir_medida(n->binario.derecha);
        printf(")");
        break;
    case NODO_LITERAL:
        if (n->literal.clase == LIT_ENTERO)
            printf("%" PRIu64, n->literal.entero);
        else
            printf("?");
        break;
    default:
        printf("?");
        break;
    }
}

static void imprimir_tipo(const TipoDato *tipo)
{
    const Forma *forma = &tipo->forma;

    printf("%s", nombre_tipo(tipo->base));
    if (tipo->base == TIPO_STRUCT)
        printf(" %s", texto_o_falta(tipo->nombre));
    if (forma->abierta)
    {
        printf("[%.*s]", (int)forma->cantidad - 1, ",,,,,,,,");
        return;
    }
    for (size_t i = 0; i < forma->cantidad; i++)
    {
        printf(i == 0 ? "[" : ", ");
        if (tipo->medidas != NULL)
            imprimir_medida(tipo->medidas->lista.elementos.elementos[i]);
        else
            printf("%zu", forma->tamano[i]);
    }
    if (forma->cantidad > 0)
        printf("]");
}

static void imprimir_indices(const ListaNodos *indices, int nivel)
{
    for (size_t i = 0; i < indices->cantidad; i++)
        imprimir_nodo(indices->elementos[i], nivel, "indice");
}

// x y v[i] van en la misma linea, lo demas debajo
static void imprimir_lugar(const Nodo *lugar, Operador operador, int nivel)
{
    const Nodo *variable = lugar;
    if (lugar != NULL && lugar->clase == NODO_INDICE)
        variable = lugar->indice.array;

    if (variable != NULL && variable->clase == NODO_VARIABLE)
    {
        printf(" %s %s\n", texto_o_falta(variable->variable.nombre), simbolo_operador(operador));
        if (lugar->clase == NODO_INDICE)
            imprimir_indices(&lugar->indice.indices, nivel);
        return;
    }
    printf(" %s\n", simbolo_operador(operador));
    imprimir_hijo(lugar, nivel, "lugar");
}

static void imprimir_hijo(const Nodo *hijo, int nivel, const char *hueco)
{
    if (hijo == NULL)
        printf("%*s%s: (falta)\n", nivel * 2, "", hueco);
    else
        imprimir_nodo(hijo, nivel, hueco);
}

static void imprimir_opcional(const Nodo *hijo, int nivel, const char *hueco)
{
    if (hijo != NULL)
        imprimir_nodo(hijo, nivel, hueco);
}

static void imprimir_lista(const ListaNodos *lista, int nivel)
{
    for (size_t i = 0; i < lista->cantidad; i++)
        imprimir_nodo(lista->elementos[i], nivel, NULL);
}

static void imprimir_literal(const DatosLiteral *literal)
{
    printf(" %s", nombre_clase_literal(literal->clase));
    if (literal->clase != LIT_INF)
        printf(" ");
    switch (literal->clase)
    {
    case LIT_ENTERO:  printf("%" PRIu64, literal->entero);                 break;
    case LIT_DECIMAL: printf("%s", texto_o_falta(literal->texto));         break;
    case LIT_CHAR:    printf("%" PRIu32, literal->codigo);                 break;
    case LIT_STR:     printf("\"%s\"", texto_o_falta(literal->texto));     break;
    case LIT_BOOL:    printf("%s", literal->booleano ? "true" : "false");  break;
    case LIT_INF:                                                          break;
    }
    printf("\n");
}

static void imprimir_nodo(const Nodo *nodo, int nivel, const char *hueco)
{
    printf("%*s", nivel * 2, "");
    if (hueco != NULL)
        printf("%s: ", hueco);
    if (nodo == NULL)
    {
        printf("(falta)\n");
        return;
    }
    printf("%s", nombre_clase_nodo(nodo->clase));

    int hijos = nivel + 1;
    switch (nodo->clase)
    {
    case NODO_PROGRAMA:
        printf("\n");
        imprimir_lista(&nodo->programa.imports, hijos);
        imprimir_lista(&nodo->programa.declaraciones, hijos);
        imprimir_lista(&nodo->programa.exports, hijos);
        break;

    case NODO_IMPORT:
        printf(" \"%s\"\n", texto_o_falta(nodo->import.ruta));
        break;

    case NODO_FUNCION:
        printf(" ");
        imprimir_tipo(&nodo->funcion.tipo_retorno);
        printf(" %s\n", texto_o_falta(nodo->funcion.nombre));
        imprimir_lista(&nodo->funcion.parametros, hijos);
        imprimir_hijo(nodo->funcion.cuerpo, hijos, "cuerpo");
        break;

    case NODO_PARAMETRO:
        printf(nodo->parametro.modificable ? " *" : " ");
        imprimir_tipo(&nodo->parametro.tipo);
        printf(" %s\n", texto_o_falta(nodo->parametro.nombre));
        break;

    case NODO_BLOQUE:
        printf("\n");
        imprimir_lista(&nodo->bloque.sentencias, hijos);
        break;

    case NODO_DECL_VAR:
        printf(nodo->decl_var.constante ? " const " : " ");
        imprimir_tipo(&nodo->decl_var.tipo);
        printf(" %s\n", texto_o_falta(nodo->decl_var.nombre));
        imprimir_opcional(nodo->decl_var.valor, hijos, "valor");
        break;

    case NODO_ASIGNACION:
        imprimir_lugar(nodo->asignacion.lugar, nodo->asignacion.operador, hijos);
        imprimir_hijo(nodo->asignacion.valor, hijos, "valor");
        break;

    case NODO_INCREMENTO:
        imprimir_lugar(nodo->incremento.lugar, nodo->incremento.operador, hijos);
        break;

    case NODO_IF:
        printf("\n");
        imprimir_hijo(nodo->if_.condicion, hijos, "condicion");
        imprimir_hijo(nodo->if_.entonces, hijos, "entonces");
        imprimir_opcional(nodo->if_.si_no, hijos, "si_no");
        break;

    case NODO_WHILE:
        printf("\n");
        imprimir_hijo(nodo->while_.condicion, hijos, "condicion");
        imprimir_hijo(nodo->while_.cuerpo, hijos, "cuerpo");
        break;

    case NODO_FOR:
        printf(" %s %s\n", nombre_tipo(nodo->for_.tipo), texto_o_falta(nodo->for_.nombre));
        imprimir_hijo(nodo->for_.desde, hijos, "desde");
        imprimir_hijo(nodo->for_.hasta, hijos, "hasta");
        imprimir_hijo(nodo->for_.cuerpo, hijos, "cuerpo");
        break;

    case NODO_RET:
        printf("\n");
        imprimir_opcional(nodo->ret.valor, hijos, "valor");
        break;

    case NODO_BREAK:
    case NODO_CONTINUE:
        printf("\n");
        break;

    case NODO_LITERAL:
        imprimir_literal(&nodo->literal);
        break;

    case NODO_VARIABLE:
        printf(" %s\n", texto_o_falta(nodo->variable.nombre));
        break;

    case NODO_LLAMADA:
        printf(" %s\n", texto_o_falta(nodo->llamada.nombre));
        imprimir_lista(&nodo->llamada.argumentos, hijos);
        break;

    case NODO_UNARIO:
        printf(" %s\n", simbolo_operador(nodo->unario.operador));
        imprimir_hijo(nodo->unario.operando, hijos, "operando");
        break;

    case NODO_BINARIO:
        printf(" %s\n", simbolo_operador(nodo->binario.operador));
        imprimir_hijo(nodo->binario.izquierda, hijos, "izquierda");
        imprimir_hijo(nodo->binario.derecha, hijos, "derecha");
        break;

    case NODO_INDICE:
        if (nodo->indice.array != NULL && nodo->indice.array->clase == NODO_VARIABLE)
        {
            printf(" %s\n", texto_o_falta(nodo->indice.array->variable.nombre));
        }
        else
        {
            printf("\n");
            imprimir_hijo(nodo->indice.array, hijos, "array");
        }
        imprimir_indices(&nodo->indice.indices, hijos);
        break;

    case NODO_LISTA:
        printf(nodo->lista.llaves ? " {}\n" : "\n");
        imprimir_lista(&nodo->lista.elementos, hijos);
        break;

    case NODO_CAMPO:
        printf(" %s\n", texto_o_falta(nodo->campo.nombre));
        imprimir_hijo(nodo->campo.objeto, hijos, "de");
        break;

    case NODO_STRUCT:
        printf(" %s\n", texto_o_falta(nodo->struct_.nombre));
        imprimir_lista(&nodo->struct_.miembros, hijos);
        break;

    case NODO_MIEMBRO:
        printf(" ");
        imprimir_tipo(&nodo->miembro.tipo);
        printf(" %s\n", texto_o_falta(nodo->miembro.nombre));
        break;

    case NODO_EXPORT:
        printf(" %s\n", texto_o_falta(nodo->export.nombre));
        break;
    }
}

void ast_imprimir(const Nodo *nodo)
{
    imprimir_nodo(nodo, 0, NULL);
}
