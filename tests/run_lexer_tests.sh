#!/usr/bin/env bash
# Uso: ./tests/run_lexer_tests.sh [prefijo]
set -u

JAEN=./build/driver
FILTRO="${1:-}"
total=0
fallos=0

if [ ! -x "$JAEN" ]; then
    echo "No encuentro $JAEN. Compila primero: cmake -S . -B build && cmake --build build"
    exit 1
fi

for entrada in tests/lexer/${FILTRO}*.jaen; do
    esperado="${entrada%.jaen}.expected"
    total=$((total + 1))

    "$JAEN" --tokens "$entrada" > /tmp/jaen_salida 2> /tmp/jaen_errores

    if diff -u "$esperado" /tmp/jaen_salida > /tmp/jaen_diff; then
        echo "OK     $entrada"
    else
        echo "FALLO  $entrada"
        cat /tmp/jaen_diff
        echo "--- stderr ---"
        cat /tmp/jaen_errores
        fallos=$((fallos + 1))
    fi
done

echo
echo "$((total - fallos)) de $total tests correctos"
[ "$fallos" -eq 0 ]
