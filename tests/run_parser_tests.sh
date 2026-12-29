#!/usr/bin/env bash
# Uso: ./tests/run_parser_tests.sh [prefijo]
set -u

JAEN=./build/driver
FILTRO="${1:-}"
total=0
fallos=0

if [ ! -x "$JAEN" ]; then
    echo "No encuentro $JAEN. Compila primero: cmake -S . -B build && cmake --build build"
    exit 1
fi

for entrada in tests/parser/${FILTRO}*.jaen; do
    esperado="${entrada%.jaen}.expected"
    total=$((total + 1))

    "$JAEN" --ast "$entrada" > /tmp/jaen_parser_salida 2> /tmp/jaen_parser_errores
    if diff -u "$esperado" /tmp/jaen_parser_salida > /tmp/jaen_parser_diff &&
       ! grep -qa -e "Sanitizer" -e "runtime error" /tmp/jaen_parser_errores; then
        echo "OK     $entrada"
    else
        echo "FALLO  $entrada"
        cat /tmp/jaen_parser_diff
        echo "--- stderr ---"
        cat /tmp/jaen_parser_errores
        fallos=$((fallos + 1))
    fi
done

echo
echo "$((total - fallos)) de $total tests correctos"
[ "$fallos" -eq 0 ]
