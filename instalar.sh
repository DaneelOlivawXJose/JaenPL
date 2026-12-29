#!/bin/bash
# Compila gjaen y lo deja en el PATH
set -e
cd "$(dirname "$(realpath "$0")")"

cmake -S . -B build > /dev/null
cmake --build build --target gjaen -j

destino="$HOME/.local/bin/gjaen"
mkdir -p "$HOME/.local/bin"
if [ -e "$destino" ] && [ ! -L "$destino" ]; then
    echo "Ya hay un $destino que no es de Jaen: no lo toco"
    exit 1
fi
ln -sfn "$PWD/build/gjaen" "$destino"

case ":$PATH:" in
    *":$HOME/.local/bin:"*) echo "Listo: gjaen programa.jaen" ;;
    *) echo "Listo. Abre otra terminal para que encuentre gjaen" ;;
esac
