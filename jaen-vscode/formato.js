'use strict';
const { enmascarar, estructura, trozos, abridor } = require('./analisis');

const PALABRAS = new Set(['if', 'elsif', 'while', 'for', 'from', 'to', 'ret', 'import', 'export', 'const', 'struct']);
const BINARIOS = new Set(['=', ':=', '+=', '-=', '*=', '/=', '==', '!=', '<', '>', '<=', '>=', '&&', '||',
                          '+', '-', '*', '/', '%', '**', '&', '|', '^', '<<', '>>']);
const SIMBOLO = /^(?:\*\*|\+\+|--|:=|\+=|-=|\*=|\/=|==|!=|<=|>=|&&|\|\||<<|>>|[^\s\w])/;
const PALABRA = /^(?:\d\w*(?:\.\d\w*)?|\w+)/;

function partir(linea) {
    const partes = [], especiales = trozos(linea);
    let i = 0, espacio = '';
    while (i < linea.length) {
        if (/\s/.test(linea[i])) { espacio += linea[i++]; continue; }
        const especial = especiales.find(t => t.ini === i);
        const texto = especial ? linea.slice(i, especial.fin)
                               : (linea.slice(i).match(PALABRA) || linea.slice(i).match(SIMBOLO))[0];
        partes.push({ texto, espacio, tipo: especial ? especial.tipo : /^\w/.test(texto) ? 'palabra' : 'simbolo' });
        i += texto.length;
        espacio = '';
    }
    return partes;
}

const esPalabraClave = p => p.tipo === 'palabra' && PALABRAS.has(p.texto);
const empiezaValor = p => p === undefined || esPalabraClave(p) ||
                          (p.tipo === 'simbolo' && ![')', ']', '}', '++', '--'].includes(p.texto));

function hayEspacio(a, b) {
    const x = a.texto, y = b.texto;
    if (a.tipo === 'comentario' || b.tipo === 'comentario') return true;
    if (a.tipo === 'simbolo' && ['(', '[', '{', '.', '!', '~'].includes(x)) return false;
    if (b.tipo === 'simbolo') {
        if ([')', ']', '}', ',', ';', ':', '.', '++', '--'].includes(y)) return false;
        if (y === '(' || y === '[') return a.tipo === 'simbolo' ? ![')', ']'].includes(x) && !a.unario : esPalabraClave(a);
    }
    if (a.unario) return b.tipo === 'simbolo' && (x + y).match(SIMBOLO)[0] !== x;
    return true;
}

function espaciar(linea) {
    const partes = partir(linea);
    let salida = '';
    partes.forEach((p, i) => {
        if (p.tipo === 'simbolo' && ['-', '*', '!', '~'].includes(p.texto))
            p.unario = !BINARIOS.has(p.texto) || empiezaValor(partes[i - 1]);
        if (i > 0) {
            const final = p.tipo === 'comentario' && i === partes.length - 1;
            salida += final ? p.espacio || ' ' : hayEspacio(partes[i - 1], p) ? ' ' : '';
        }
        salida += p.texto;
    });
    return salida;
}

const piezas = texto => partir(texto).map(p => p.texto.replace(/[ \t]+$/gm, '')).join('\0');

function formatear(texto, tab = '    ') {
    const original = texto.replace(/\r\n?/g, '\n');
    const partes = trozos(original);
    const sinCerrar = partes.some(t => {
        const deLinea = t.tipo === 'comentario' && !/^(\/\*|HH88)/.test(original.slice(t.ini, t.fin));
        return !t.cerrado && !deLinea;
    });
    if (sinCerrar || estructura(original).length > 0)
        return null;

    const lineas = original.split('\n'), mascara = enmascarar(original).split('\n');
    const inicios = [0];
    for (const l of lineas) inicios.push(inicios[inicios.length - 1] + l.length + 1);
    const largos = partes.filter(t => original.slice(t.ini, t.fin).includes('\n'));

    const salida = [];
    let nivel = 0, abre = false, cierra = false;
    lineas.forEach((linea, i) => {
        const continua = largos.some(t => t.ini < inicios[i] && inicios[i] < t.fin);
        const empieza = largos.some(t => t.ini >= inicios[i] && t.ini < inicios[i + 1]);
        const codigo = mascara[i].trim();
        const fin = /^end\b/.test(codigo), rama = /^(elsif|else)\b/.test(codigo), bloque = abridor(mascara[i]) !== null;
        const ultima = salida[salida.length - 1];

        if (!continua && linea.trim() === '') {
            if (!abre && ultima !== undefined && ultima !== '') salida.push('');
            return;
        }
        if (fin) nivel--;
        if (fin || rama)
            while (salida.length > 0 && salida[salida.length - 1] === '') salida.pop();
        if (!continua && nivel === 0 && !fin && ultima) {
            const tieneComentario = /^\s*(\/\/|\/\*|HH)/.test(ultima) || /\*\/$|88HH$/.test(ultima);
            if (cierra || (bloque && !tieneComentario))
                salida.push('');
        }

        const sangria = tab.repeat(Math.max(nivel - (rama ? 1 : 0), 0));
        salida.push(continua ? linea.trimEnd() : sangria + (empieza ? linea.trim() : espaciar(linea.trim())));
        if (bloque) nivel++;
        abre = bloque || rama;
        cierra = nivel === 0 && fin;
    });
    while (salida.length > 0 && salida[salida.length - 1] === '') salida.pop();

    const nuevo = salida.length === 0 ? '' : salida.join('\n') + '\n';
    if (piezas(nuevo) !== piezas(original))
        return null;
    return nuevo;
}

module.exports = { formatear };
