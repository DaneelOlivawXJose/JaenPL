#define _POSIX_C_SOURCE 200809L

#include "stdio.h"
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include "driver.h"
#include "./lexer/lexer.h"
#include "./parser/parser.h"
#include "./modulos/modulos.h"
#include "./semantico/semantico.h"
#include "./generador/generador.h"

// Devuelve el C en un fichero temporal
static FILE* generar_c(const char* ruta, Nodo* programa)
{
    Modulos modulos = modulos_cargar(ruta, programa);
    semantico_main(&modulos);

    FILE* temporal = tmpfile();
    if (temporal == NULL)
    {
        fprintf(stderr, "No se puede crear el fichero temporal\n");
        exit(ERR_GENERADOR);
    }
    generador_main(&modulos, temporal);
    modulos_liberar(&modulos);
    rewind(temporal);
    return temporal;
}

static bool termina_en(const char* texto, const char* final)
{
    size_t largo = strlen(texto), largo_final = strlen(final);
    return largo > largo_final && strcmp(texto + largo - largo_final, final) == 0;
}

static bool es_carpeta(const char* ruta)
{
    struct stat datos;
    return stat(ruta, &datos) == 0 && S_ISDIR(datos.st_mode);
}

// Sin -en, al directorio actual
static char* ruta_salida(const char* fuente, const char* en)
{
    const char* barra = strrchr(fuente, '/');
    const char* nombre = barra == NULL ? fuente : barra + 1;
    int largo = (int)(strlen(nombre) - strlen(".jaen"));

    bool carpeta = en != NULL && (es_carpeta(en) || en[strlen(en) - 1] == '/');
    size_t bytes = strlen(nombre) + (en == NULL ? 0 : strlen(en)) + 2;
    char* salida = malloc(bytes);
    if (salida == NULL)
    {
        fprintf(stderr, "No queda memoria\n");
        exit(ERR_GENERADOR);
    }

    if (en == NULL)
        snprintf(salida, bytes, "%.*s", largo, nombre);
    else if (carpeta)
        snprintf(salida, bytes, "%s/%.*s", en, largo, nombre);
    else
        snprintf(salida, bytes, "%s", en);
    return salida;
}

// gcc lee el C por la entrada estandar
static int compilar_c(FILE* codigo, const char* salida)
{
    fflush(stdout);
    pid_t hijo = fork();
    if (hijo == 0)
    {
        dup2(fileno(codigo), STDIN_FILENO);
        execlp("gcc", "gcc", "-w", "-O2", "-fwrapv", "-x", "c", "-", "-o", salida, "-lm", (char*)NULL);
        fprintf(stderr, "No se puede ejecutar gcc: hay que tenerlo instalado\n");
        _exit(127);
    }

    int estado;
    if (hijo < 0 || waitpid(hijo, &estado, 0) < 0 || !WIFEXITED(estado) || WEXITSTATUS(estado) != 0)
    {
        fprintf(stderr, "No se ha podido crear %s\n", salida);
        return ERR_GENERADOR;
    }
    return 0;
}

static int error_uso(void)
{
    fprintf(stderr, "Uso: gjaen programa.jaen [-en salida]\n"
                    "     salida: el nombre del ejecutable, o la carpeta donde dejarlo\n");
    return ERR_USO;
}

static int gjaen(int argc, char* argv[])
{
    char* fuente = NULL;
    const char* en = NULL;
    for (int i = 1; i < argc; i++)
    {
        bool es_en = strcmp(argv[i], "-en") == 0 || strcmp(argv[i], "-o") == 0;
        if (es_en && en == NULL && i + 1 < argc && argv[i + 1][0] != '\0')
            en = argv[++i];
        else if (argv[i][0] != '-' && fuente == NULL)
            fuente = argv[i];
        else
            return error_uso();
    }
    if (fuente == NULL)
        return error_uso();
    if (!termina_en(fuente, ".jaen") || termina_en(fuente, "/.jaen"))
    {
        fprintf(stderr, "%s no es un archivo .jaen\n", fuente);
        return ERR_NO_PUNTO_JAEN;
    }
    if (en != NULL && termina_en(en, ".jaen"))
    {
        fprintf(stderr, "-en %s: ahi va el ejecutable, y machacaria un .jaen\n", en);
        return ERR_USO;
    }

    ListaTokens lista_tokens = lexer_main(fuente, false);
    if (lista_tokens.tokens == NULL)
        return ERR_LEXER;
    FILE* codigo = generar_c(fuente, parser_main(lista_tokens));
    free(lista_tokens.tokens);
    free(lista_tokens.fuente);

    char* salida = ruta_salida(fuente, en);
    int resultado = compilar_c(codigo, salida);
    free(salida);
    fclose(codigo);
    return resultado;
}

// Para el editor: lee el programa por la entrada estandar y solo dice si hay un error
static int comprobar(const char* ruta)
{
    size_t largo = 0, capacidad = 4096, leidos;
    char* texto = malloc(capacidad);
    while (texto != NULL && (leidos = fread(texto + largo, 1, capacidad - largo - 1, stdin)) > 0)
    {
        largo += leidos;
        if (largo + 1 == capacidad)
            texto = realloc(texto, capacidad *= 2);
    }
    if (texto == NULL)
    {
        fprintf(stderr, "No queda memoria\n");
        return ERR_GENERADOR;
    }
    texto[largo] = '\0';

    ListaTokens lista_tokens = lexer_texto(texto, 1, false);
    if (lista_tokens.tokens == NULL)
        return ERR_LEXER;
    fclose(generar_c(ruta, parser_main(lista_tokens)));
    free(lista_tokens.tokens);
    free(lista_tokens.fuente);
    return 0;
}

// --tokens, --ast y --c son para depurar
int main(int argc, char* argv[])
{
    if (argc < 2 || strncmp(argv[1], "--", 2) != 0)
        return gjaen(argc, argv);
    if (argc < 3)
        return error_uso();
    if (strcmp(argv[1], "--comprobar") == 0)
        return comprobar(argv[2]);

    char *p = strstr(argv[POS_PUNTO_JAEN], ".jaen");

    if (p != NULL && strlen(p) == 5 && p != argv[POS_PUNTO_JAEN])
    {
        fprintf(stderr, "[QUITAR] Archivo .jaen encontrado\n");

        // Empieza el lexer
        bool ver_c = strcmp(argv[1], "--c") == 0;
        bool ver_ast = strcmp(argv[1], "--ast") == 0;
        ListaTokens lista_tokens = lexer_main(argv[POS_PUNTO_JAEN], !ver_ast && !ver_c);
        if (lista_tokens.tokens != NULL)
        {
            fprintf(stderr, "[QUITAR] Lexer correcto\n");
            Nodo* programa = NULL;
            if (ver_ast)
            {
                programa = parser_main(lista_tokens);
                ast_imprimir(programa);
            }
            else if (ver_c)
            {
                FILE* temporal = generar_c(argv[POS_PUNTO_JAEN], parser_main(lista_tokens));
                int c;
                while ((c = fgetc(temporal)) != EOF)
                    putchar(c);
                fclose(temporal);
            }

            ast_liberar(programa);
            free(lista_tokens.tokens);
            free(lista_tokens.fuente);
            return 0;
        } else {
            fprintf(stderr, "A saber que pollas habras liao que el lexer no ha tokenizado bien\n");
            return ERR_LEXER;
        }
    } else {
        fprintf(stderr, "Empezamos mal si no ponemos un archivo .jaen\n");
        return ERR_NO_PUNTO_JAEN;
    }
}

