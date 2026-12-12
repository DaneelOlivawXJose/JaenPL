#include "stdio.h"
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include "driver.h"
#include "./lexer/lexer.h"


// TODO: Poner flags para solo lexer, etc

int main(int argc, char* argv[])
{
    if (argc < 3) return -1;

    // Primero veo que es .jaen
    char *p = strstr(argv[POS_PUNTO_JAEN], ".jaen");
        
    if (p != NULL && strlen(p) == 5 && p != argv[POS_PUNTO_JAEN]) 
    {
        fprintf(stderr, "[QUITAR] Archivo .jaen encontrado\n");
        // Abrir archivo

        // EMPIEZA EL LEXER MARICOON
        int res_lexer = lexer_main(argv[POS_PUNTO_JAEN]);
        if (res_lexer == 0)
        {
            fprintf(stderr, "[QUITAR] Lexer correcto\n");
            return 0;
        } else {
            fprintf(stderr, "A saber que pollas habras liao que el lexer no ha tokenizado bien\n");
            return ERR_LEXER;
        }


        
        
    } else {
        fprintf(stderr, "Empezamos mal si no ponemos un archivo .jaen puto subnormal mongolo de los cojones\n");
        return ERR_NO_PUNTO_JAEN;
    }
}


/*
    cmake -S . -B build
    cmake --build build
    ./build/driver holamundo.jaen

    TESTS LEXER
    ./tests/run_lexer_tests.sh

    ./build/driver --tokens tests/lexer/35_error_punto.jaen 2>/dev/null | diff -y tests/lexer/35_error_punto.expected - | less
*/