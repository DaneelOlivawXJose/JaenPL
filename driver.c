#include "stdio.h"
#include <string.h>
#include <ctype.h>

#define POS_PUNTO_JAEN 1

// Codigos return
#define ERR_NO_PUNTO_JAEN 1
#define ERR_ABRIR_JAEN 2


// TODO: Poner flags para solo lexer, etc

int main(int argc, char* argv[])
{
    if (argc < 2) return -1;

    // Primero veo que es .jaen
    char *p = strstr(argv[POS_PUNTO_JAEN], ".jaen");
        
    if (p != NULL && strlen(p) == 5 && p != argv[POS_PUNTO_JAEN]) 
    {
        printf("[QUITAR] Archivo .jaen encontrado\n");
        // Abrir archivo
        FILE *archivo_jaen = fopen(argv[1], "r");
        if (archivo_jaen == NULL)
        {
            printf("NO se puede abrir el archivo PERRRRROOOOOO");
            return ERR_ABRIR_JAEN;
        }

        char linea[256];
        while(fgets(linea, sizeof(linea), archivo_jaen) != NULL)
        {
            // Quito el \n final si existe
            linea[strcspn(linea, "\r\n")] = '\0';

            // Segmentar por espacios y analizar cada palabra ? 
        }

        fclose(archivo_jaen);
        return 0;
    } else {
        printf("Empezamos mal si no ponemos un archivo .jaen subnormal\n");
        return ERR_NO_PUNTO_JAEN;
    }
}