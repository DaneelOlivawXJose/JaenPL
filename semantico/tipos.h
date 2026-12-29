#ifndef TIPOS_H
#define TIPOS_H

#include "../parser/ast.h"

extern const TipoDato SIN_TIPO;

TipoDato tipo_simple(Tipo base);

bool es_array(TipoDato tipo);
bool es_struct(TipoDato tipo);
bool es_entero(TipoDato tipo);
bool es_decimal(TipoDato tipo);
bool mismo_tipo(TipoDato a, TipoDato b);

TipoDato tipo_elemento(TipoDato array);         // f32[2, 3] -> f32
TipoDato tipo_fila(TipoDato array);             // f32[2, 3] -> f32[3]
size_t total_elementos(const Forma *forma);

typedef struct { char texto[320]; } TextoTipo;
TextoTipo texto_tipo(TipoDato tipo);

// a_u8 -> u8
Tipo tipo_casteo(const char *funcion);

bool es_lugar(const Nodo *n);
// motores[2].pos[0] -> motores
const Nodo *raiz_lugar(const Nodo *n);

#endif
