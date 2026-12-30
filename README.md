# Jaén (con tilde, mamadla anglosajones peerrooooos)

[Yo, me, mí, conmigo](https://www.youtube.com/watch?v=VEVr5i4EvmA)

El pináculo de un historial académico de 21 años exactos, un lenguaje de programación hecho desde 0, con claros signos de deficiencia mental en
algunas partes y un claro gusto por Adult Swim.

**EXTRA**: @Lolalolita se va a varear olivos a Valdepeñas de Jaén

<div align="center">
<img src="imgs/lolalolita.jpeg" width="350"/>
</div>

```
// hola.jaen
f32 media(f32[] v):
    f32 suma
    for i from 0 to len(v) - 1:
        suma += v[i]
    end
    ret suma / len(v)
end

i32 main():
    f32[] datos = [1, 2, 6]
    out("Media: {media(datos)}\n")
    ret 0
end

// a que esta guapo eo
```

## Instalación para instalar

[Música ambiental terca](https://www.youtube.com/watch?v=9Y8OA70vmeY)

Diría que esto es obvio, pero bueno: hace falta Linux (o WSL), `gcc` y `cmake` 3.16 o superior.
Si no tienes esto, es tan fácil como cambiar instalar.sh

```bash
git clone https://github.com/DaneelOlivawXJose/JaenPL.git
cd JaenPL
./instalar.sh
```

## Huso (ea)

```bash
gjaen hola.jaen               # crea ./hola
gjaen hola.jaen -en robot     # crea ./robot
gjaen hola.jaen -en bin/      # crea bin/hola (la carpeta tiene que existir)
./hola
```

## Extensión de VS Code

Colores, errores al escribir, sugerencias y formateo con `Ctrl+K`. Está en [`jaen-vscode/`](jaen-vscode/).

1. Descarga `jaen.vsix` de [Releases](https://github.com/DaneelOlivawXJose/JaenPL/releases).
2. En VS Code: Extensiones → `...` → **Instalar desde VSIX**.

## El lenguaje (0 originalidad al respecto)

<div align="center">
<img src="imgs/iqmeme.jpeg" width="500"/>
</div>

**Tipos:** `u8` `u16` `u32` `u64` `i8` `i16` `i32` `i64` `f32` `f64` `bool` `char` `str`

**Variables**

```
u8 x = 3
f32 y               // empieza a 0
z := 2.5            // tipo deducido
const u32 N = 4
i32 max = inf    // el mayor i32 posible
```

**Control:** `if` / `elsif` / `else`, `while`, `for`, `break` y `continue`.
`for i from 0 to 3` incluye el 3.

**Arrays**

```
f32[N] v                      // tamaño fijo
f32[2, 3] m = [[1, 2, 3], [4, 5, 6]]
m[1, 2] = 9

f32[,] libre                  // tamaño variable
redim(libre, [N, 2])          // conserva los datos que quepan
```

Me vas a comparar con C, esto es mucho más intuitivo y rápido de escribir hombre, no me jodas

<div align="center">
<img src="imgs/sonrisa.jpeg" width="950"/>
</div>

**Funciones.** No pueden modificar lo que reciben, salvo que el parámetro lleve `*`.

```
void escalar(*f32[,] m, f32 k):
    for i from 0 to len(m) - 1:
        for j from 0 to len(m, 1) - 1:
            m[i, j] *= k
        end
    end
end
```

**Structs**

```
struct Motor:
    u8 pin
    f32 pos, vel
end

struct Motor motor = {3, 0, 1.5}
```

Copiada histórica de C

**Imports.** Solo se ve lo que el otro fichero pone en `export`, que va al final. Se pueden exportar funciones, structs y `const`.

```
import "lib/mates"            // lib/mates.jaen, desde la carpeta de este fichero
export sumar, factorial       // la última línea de lib/mates.jaen
```

**Argumentos:** `i32 main(i32 argc, str[] argv)`

**Funciones incluidas**

| Función                         | Qué hace                                           |
| ------------------------------- | -------------------------------------------------- |
| `out("x = {x}\n")`              | Escribe por pantalla                               |
| `len(v)`, `len(m, 1)`, `len(s)` | Tamaño de un array, de una dimensión o de un texto |
| `redim(v, [n])`                 | Cambia el tamaño de un array                       |
| `a_f32(x)`, `a_u8(x)`...        | Convierte entre números                            |
| `a_str(v)`                      | Crea un texto con las letras de un `char[]`        |

Los errores dicen la línea. Al ejecutar, salirse de un array para el programa.

## Extensión

Vete a jaen-vscode y leete el README

<div align="center">
<img src="imgs/mandle.jpg" width="350"/>
<figcaption><em>Mis README.md</em></figcaption>

</div>

## Qué falta

- Muchas cosas
- Hacer la versión sin C, en ensamblador puro (está de camino, falta muy poquito queridos fologüers, aunque esta sirve bastante bien para usarla en micros)
- [No respeto autoridad (clean code), de siempre me ha gustao' insultarle, 0:29](https://www.youtube.com/watch?v=vEZmOijBU14)
- Fin

## Carpetas

| Carpeta      | Qué hay                   |
| ------------ | ------------------------- |
| `lexer/`     | Texto a tokens            |
| `parser/`    | Tokens a árbol            |
| `modulos/`   | Carga los `import`        |
| `semantico/` | Comprueba nombres y tipos |
| `generador/` | Árbol a C                 |
| `errores/`   | Mensajes de error         |
| `tests/`     | Pruebas                   |

## Tests

```bash
cmake -S . -B build && cmake --build build
./tests/run_lexer_tests.sh
./tests/run_parser_tests.sh
./tests/run_generador_tests.sh
./tests/run_gjaen_tests.sh
```

Para ver los pasos intermedios: `./build/driver --tokens`, `--ast` o `--c`, seguido del `.jaen`.

## Reflexión profunda

Con suficiente capacidad de abstracción, podemos mirar la historia y aparecen patrones de comportamiento humano muy marcados. Algunos son genuinos: los construimos a propósito. Otros son automáticos: nos pasan sin que los elijamos. Podemos desarrollar un comportamiento abstracto aplicable a varios ejemplos, que compartan este comportamiento.

Un patrón genuino que es fácil reconocer es el reduccionismo. Prácticamente toda la evolución de la ciencia, incluso desde antes de poder llamarla así, se ha apoyado en él para ampliar y abstraer teorías: aislar lo más pequeño posible, estudiar sus propiedades y, a partir de ahí, entender el comportamiento global. El átomo, la física de partículas, el cálculo, la química, incluso la sociología. Puede nacer de la intuición, pero es un comportamiento deliberado y desarrollado.

Entre los patrones automáticos está el sobreabastecimiento. Cuando los opioides se comercializaron para aliviar casi cualquier dolencia y después se restringieron, mucha gente se había vuelto dependiente. No solo por la abstinencia física, sino por algo psicológico: sin ellos no sabían soportar el dolor. Se les había olvidado cómo sobrellevarlo. Algo parecido ocurrió con la comida rápida y la obesidad.

El lector atento puede preguntarse qué relación hay entre los patrones de sobreabastecimiento, el nexo común es la abundancia y facilidad, que deben ir de la mano. Si se dan estas 2 características, sumadas a solucionar un problema (sea o no importante, es indiferente), se dará (puede ser que por nuestra propia naturaleza humana) un fenómeno de sobreabastecimiento, y ya que cada uno juzgue qué consecuencias o qué beneficios trae cada uno (no voy a pensar yo por ti, chorra).
Hay herramientas que amplían, y otras que destruyen, una calculadora amplía y extiende, entendiendo antes los fundamentos y sabiéndolos desarrollar de cabeza. Una IA es tan potente que no requiere entender nada detrás, ni si quiera preocuparse.

[Reflexión a colación, de hace 10 años, y ya se veían por dónde iban los tiros](https://www.youtube.com/watch?v=ICuzdNcgo64)

Hoy empieza a pasar lo mismo con la IA (29/12/2026). Hay quien la usa como si fuera un opiáceo: ya no sabe desenvolverse sin ella en lo tecnológico, ni siquiera en su vida personal, y va perdiendo autosuficiencia en muchos ámbitos.

Cierre: es una reflexión que he estado pensando mientras leía Gödel, Escher, Bach de Douglas Hofstadter, no preguntes por qué, a veces no entiendo ni yo que neuronas disparan qué pensamientos, alguna relación tendrá, digo yo, loco no estoy, espero. Igual podría desarrollar más la argumentación pero me voy, que hoy toca Cats y hay que ponerse recio. Dicho lo cual, no hay cierre, el cierre son los amigos que hacemos por el camino.

[21 años con moscas en la sesera me río de esos superdotados, 0:22](https://www.youtube.com/watch?v=7o2Jh2WUf5M&list=OLAK5uy_m1BnIbhkFQE3Hk4DHPRfc8H94FyyktlZ4&index=4)

## Multimedia obligatoria para programar en Jaén

- [Ruido Blanco Extra Relajante LoFi 150Hz Bineural ADHD High IQ](https://www.youtube.com/watch?v=KFL1w-Ptrks)
- [Top 60s España](https://www.youtube.com/watch?v=H3xVHJP6qws&t=753s)
- [Hola mundo en Jaén, 5:00](https://www.youtube.com/watch?v=JWqxPp6SvMw)

<div align="center">
<img src="imgs/mollydreams.JPG" width="650"/>
<figcaption><em>Molly Dreams</em></figcaption>

[\0](https://www.youtube.com/watch?v=IHnERlSI_0I)

</div>
