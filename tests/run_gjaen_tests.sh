#!/bin/bash
# Uso: ./tests/run_gjaen_tests.sh
GJAEN="$PWD/build/gjaen"
D=$(mktemp -d)
trap 'rm -rf "$D"' EXIT
cd "$D" || exit 1
mkdir -p src/lib "con espacio" bin
printf 'u8 tres():\n    ret 3\nend\nexport tres\n' > src/lib/n.jaen
printf 'import "lib/n"\ni32 main():\n    out("hola ", tres())\n    ret 7\nend\n' > src/p.jaen
printf 'i32 main():\n    x = 1\n    ret 0\nend\n' > mal.jaen
printf 'i32 main():\n    @\nend\n' > lexico.jaen

total=0; bien=0
# comprobar nombre codigo ejecutable argumentos...
comprobar() {
    local nombre=$1 codigo=$2 ejecutable=$3; shift 3
    "$GJAEN" "$@" > salida 2>&1; local obtenido=$?
    local ok=si
    [ $obtenido = "$codigo" ] || ok=no
    if [ -n "$ejecutable" ]; then
        [ "$("./$ejecutable"; echo " $?")" = "hola 3 7" ] || ok=no
        [ -s salida ] && ok=no
        rm -f "$ejecutable"
    else
        [ -s salida ] || ok=no
    fi
    total=$((total + 1))
    if [ $ok = si ]; then bien=$((bien + 1)); echo "OK     $nombre"
    else echo "FALLO  $nombre (codigo $obtenido)"; cat salida; fi
}
comprobar sin_en          0 p             src/p.jaen
comprobar en_archivo      0 bin/otro      src/p.jaen -en bin/otro
comprobar en_carpeta      0 bin/p         src/p.jaen -en bin
comprobar en_con_espacio  0 "con espacio/p" src/p.jaen -en "con espacio/"
comprobar en_delante      0 q             -en q src/p.jaen
comprobar con_o           0 q             src/p.jaen -o q
printf 'i32 main(i32 argc, str[] argv):\n    for i from 1 to argc - 1:\n        out("[", argv[i], "]")\n    end\n    ret argc\nend\n' > args.jaen
"$GJAEN" args.jaen; total=$((total + 1))
if [ "$(./args uno "dos y tres" ""; echo $?)" = "[uno][dos y tres][]4" ]; then bien=$((bien + 1)); echo "OK     argumentos"
else echo "FALLO  argumentos"; fi
comprobar semantico       1 ""            mal.jaen
comprobar lexico          3 ""            lexico.jaen
comprobar no_existe       3 ""            nada.jaen
comprobar no_jaen         1 ""            salida
comprobar sin_nada        5 ""
comprobar en_sin_valor    5 ""            src/p.jaen -en
comprobar machacar        5 ""            src/p.jaen -en mal.jaen
comprobar carpeta_no_esta 4 ""            src/p.jaen -en nada/
[ -e mal ] && { echo "FALLO  un programa con errores deja un ejecutable"; bien=$((bien - 1)); }
echo
echo "$bien de $total tests correctos"
[ $bien = $total ]
