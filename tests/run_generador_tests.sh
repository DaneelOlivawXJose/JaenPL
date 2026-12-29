#!/usr/bin/env bash
# Uso: ./tests/run_generador_tests.sh [prefijo]
set -u

JAEN=./build/driver
FILTRO="${1:-}"

if [ ! -x "$JAEN" ]; then
    echo "No encuentro $JAEN. Compila primero: cmake -S . -B build && cmake --build build"
    exit 1
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

un_test() {
    entrada="$1"
    base="$TMP/$(basename "$entrada" .jaen)"

    if "$JAEN" --c "$entrada" > "$base.c" 2> "$base.err"; then
        if gcc -O1 -fwrapv -o "$base" "$base.c" -lm 2>> "$base.err"; then
            timeout 10 "$base" > "$base.out"
            echo "[codigo $?]" >> "$base.out"
        else
            echo "gcc no compila el C generado" > "$base.out"
        fi
    else
        codigo=$?
        cp "$base.c" "$base.out"
        echo "[codigo $codigo]" >> "$base.out"
    fi

    if diff -u "${entrada%.jaen}.expected" "$base.out" > "$base.diff" &&
       ! grep -qa -e "Sanitizer" -e "runtime error" "$base.err"; then
        echo "OK     $entrada"
    else
        echo "FALLO  $entrada"
        cat "$base.diff" "$base.err"
    fi
}
export -f un_test
export JAEN TMP

printf '%s\n' tests/generador/${FILTRO}*.jaen |
    xargs -P 8 -I{} bash -c 'un_test "$1" > "$TMP/$(basename "$1" .jaen).res"' _ {}

cat "$TMP"/*.res
total=$(ls "$TMP"/*.res | wc -l)
fallos=$(cat "$TMP"/*.res | grep -ac '^FALLO')
echo
echo "$((total - fallos)) de $total tests correctos"
[ "$fallos" -eq 0 ]
