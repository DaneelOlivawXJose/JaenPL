#include <stdio.h>
#include "driver.h"
#include "lexer.h"

char* leer_archivo_completo(const char* archivo_jaen_text)
{
    FILE *archivo_jaen = fopen(archivo_jaen_text, "r");
    if (archivo_jaen == NULL)
    {
        printf("NO se puede abrir el archivo PERRRRROOOOOO");
        return NULL;
    }

    int c;
    size_t tam = 0;
    while((c = fgetc(archivo_jaen)) != EOF)
    {
        tam++;
    }
    // Para el \0
    tam++;
    rewind(archivo_jaen);

    char* buffer = malloc((tam+1) * sizeof(char));
    fread(buffer, sizeof(char), tam, archivo_jaen);
    buffer[tam] = '\0';

    
    fclose(archivo_jaen);
    return buffer;
}

int lexer_main(char* archivo_jaen_text)
{
    // Guardo en buffer el contenido de .jaen
    char* buffer = leer_archivo_completo(archivo_jaen_text);
    

    free(buffer);
    return 0;
}