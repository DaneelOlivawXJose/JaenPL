'use strict';

const DIMS = '(?:\\s*\\[[^\\]]*\\])?';
const TIPO = `(?:struct\\s+\\w+|[uif]\\d+|bool|char|str)${DIMS}`;
const CABECERA = new RegExp(`^\\s*(void|${TIPO})\\s*(?<=[\\s\\]])(\\w+)\\s*\\((.*)$`);
const STRUCT = /^\s*struct\s+(\w+)\s*:?\s*$/;
const VARIABLE = new RegExp(`^\\s*(const\\s+)?(${TIPO})\\s*(?<=[\\s\\]])(\\w+)\\s*(?:=|$)`);
const DEDUCIDA = /^\s*(const\s+)?(\w+)\s*:=\s*(.*)$/;
const FOR = new RegExp(`^\\s*for\\s+(?:(${TIPO})\\s+)?(\\w+)\\s+from\\b`);
const CAMPOS = new RegExp(`^\\s*(${TIPO})\\s*(?<=[\\s\\]])(\\w+(?:\\s*,\\s*\\w+)*)\\s*$`);
const PARAMETRO = new RegExp(`^\\s*(\\*?)\\s*(${TIPO})\\s*(?<=[\\s\\]])(\\w+)\\s*$`);

function trozos(texto) {
    const lista = [];
    let i = 0;
    const hasta = (marca, desde) => {
        const p = texto.indexOf(marca, desde);
        return p < 0 ? { fin: texto.length, cerrado: false } : { fin: p + marca.length, cerrado: true };
    };
    const linea = desde => {
        const p = texto.indexOf('\n', desde);
        return { fin: p < 0 ? texto.length : p, cerrado: false };
    };
    while (i < texto.length) {
        const c = texto[i];
        let tipo = null, r = null;
        if (texto.startsWith('//', i)) { tipo = 'comentario'; r = linea(i); }
        else if (texto.startsWith('/*', i)) { tipo = 'comentario'; r = hasta('*/', i + 2); }
        else if (texto.startsWith('HH88', i)) { tipo = 'comentario'; r = hasta('88HH', i); }
        else if (texto.startsWith('HH', i) && texto[i + 2] !== '8') { tipo = 'comentario'; r = linea(i); }
        else if (c === '"' || c === "'") {
            tipo = c === '"' ? 'texto' : 'char';
            let j = i + 1;
            while (j < texto.length && texto[j] !== c && texto[j] !== '\n')
                j += texto[j] === '\\' && texto[j + 1] !== '\n' ? 2 : 1;
            const cerrado = texto[j] === c;
            r = { fin: Math.min(cerrado ? j + 1 : j, texto.length), cerrado };
        }
        else if (/\w/.test(c)) {
            while (i < texto.length && /\w/.test(texto[i])) i++;
            continue;
        }
        if (tipo === null) { i++; continue; }
        lista.push({ tipo, ini: i, fin: r.fin, cerrado: r.cerrado });
        i = Math.max(r.fin, i + 1);
    }
    return lista;
}

function enmascarar(texto) {
    let salida = '', antes = 0;
    for (const t of trozos(texto)) {
        const dentro = texto.slice(t.ini, t.fin);
        salida += texto.slice(antes, t.ini);
        salida += t.tipo === 'comentario' ? dentro.replace(/[^\n]/g, ' ')
                                          : dentro[0] + dentro.slice(1).replace(/[^\n]/g, '\x01');
        antes = t.fin;
    }
    return salida + texto.slice(antes);
}

function codigoAntes(texto, pos) {
    const inicio = texto.lastIndexOf('\n', pos - 1) + 1;
    for (const t of trozos(texto)) {
        if (t.ini >= pos)
            break;
        if (t.fin < pos || (t.fin === pos && t.cerrado))
            continue;
        if (t.tipo !== 'texto')
            return null;
        let llave = -1;
        for (let i = t.ini + 1; i < pos; i++) {
            if (texto[i] === '\\') i++;
            else if (llave < 0 && texto.startsWith('{{', i)) i++;
            else if (texto[i] === '{') llave = i;
            else if (texto[i] === '}') llave = -1;
        }
        return llave < 0 ? null : texto.slice(llave + 1, pos);
    }
    return texto.slice(inicio, pos);
}

const sangria = linea => linea.match(/^\s*/)[0].length;

function abridor(linea) {
    const m = linea.match(/^\s*(if|while|for)\b/);
    if (m) return m[1];
    if (CABECERA.test(linea)) return 'funcion';
    if (STRUCT.test(linea)) return 'struct';
    return null;
}

const NOMBRES = { if: 'este if', while: 'este while', for: 'este for', funcion: 'esta funcion', struct: 'este struct' };

function buscarEnd(lineas, usarSangria) {
    const errores = [], pila = [];
    const falta = b => errores.push({ linea: b.linea, mensaje: `falta el end de ${NOMBRES[b.que]}` });
    lineas.forEach((l, i) => {
        const que = abridor(l);
        if (que === 'funcion' || que === 'struct' || /^\s*export\b/.test(l))
            pila.splice(0).forEach(falta);
        if (que !== null)
            pila.push({ que, linea: i, sangria: sangria(l) });
        else if (/^\s*end\b/.test(l)) {
            if (usarSangria && pila.some(b => b.sangria === sangria(l)))
                while (pila[pila.length - 1].sangria > sangria(l)) falta(pila.pop());
            if (pila.pop() === undefined)
                errores.push({ linea: i, mensaje: 'este end sobra' });
        }
    });
    pila.forEach(falta);
    return errores;
}

function estructura(texto) {
    const lineas = enmascarar(texto).replace(/\r/g, '').split('\n');
    const errores = [];
    lineas.forEach((l, i) => {
        const m = l.match(/^\s*(elsif|else)\b/);
        const que = m ? m[1] : abridor(l);
        if (que === null || /:\s*$/.test(l))
            return;
        const dentro = /:(?!=)/.test(l);
        errores.push({ linea: i, mensaje: dentro ? 'detras de : hay que saltar de linea' : 'faltan los : al final' });
    });

    const sin = buscarEnd(lineas, false);
    if (sin.length > 0) {
        const con = buscarEnd(lineas, true);
        errores.push(...(con.length > 0 ? con : sin));
    }
    return errores.sort((a, b) => a.linea - b.linea);
}

function partir(texto) {
    const partes = [];
    let nivel = 0, actual = '';
    for (const c of texto) {
        if (c === ')' && nivel === 0) break;
        if ('([{'.includes(c)) nivel++;
        if (')]}'.includes(c)) nivel--;
        if (c === ',' && nivel === 0) { partes.push(actual); actual = ''; }
        else actual += c;
    }
    partes.push(actual);
    return partes.map(p => p.trim()).filter(p => p !== '');
}

const limpio = tipo => tipo.replace(/\s+/g, ' ').trim();

function simbolos(texto) {
    const originales = texto.replace(/\r/g, '').split('\n');
    const lineas = enmascarar(texto).replace(/\r/g, '').split('\n');
    const s = { imports: [], exports: [], funciones: [], structs: [], variables: [] };
    const pila = [];
    let funcion = null, struct = null;

    const comentario = i => {
        const doc = [];
        while (i > 0 && /^\s*\/\//.test(originales[i - 1])) doc.unshift(originales[--i].replace(/^\s*\/\/\s?/, ''));
        return doc.join('\n');
    };
    const cerrar = i => {
        const bloque = pila.pop();
        if (bloque !== undefined)
            bloque.variables.forEach(v => { v.hasta = i; });
    };
    const variable = (v, i) => {
        Object.assign(v, { linea: i, hasta: Infinity, global: funcion === null, doc: comentario(i) });
        s.variables.push(v);
        if (pila.length > 0) pila[pila.length - 1].variables.push(v);
    };

    lineas.forEach((l, i) => {
        let m;
        if (/^\s*import\b/.test(l)) {
            m = originales[i].match(/^\s*import\s+"([^"]+)"/);
            if (m) s.imports.push({ ruta: m[1], linea: i });
            return;
        }
        if ((m = l.match(/^\s*export\s+(.*)$/))) {
            s.exports.push(...partir(m[1]));
            return;
        }
        if ((m = l.match(CABECERA))) {
            while (pila.length > 0) cerrar(i);
            struct = null;
            const parametros = partir(m[3]).map(p => p.match(PARAMETRO)).filter(p => p !== null)
                .map(p => ({ nombre: p[3], tipo: limpio(p[2]), modificable: p[1] === '*' }));
            funcion = { nombre: m[2], tipo: limpio(m[1]), parametros, linea: i, doc: comentario(i) };
            s.funciones.push(funcion);
            pila.push({ variables: [] });
            for (const p of parametros) variable({ nombre: p.nombre, tipo: p.tipo, parametro: true }, i);
            return;
        }
        if ((m = l.match(STRUCT))) {
            while (pila.length > 0) cerrar(i);
            funcion = null;
            struct = { nombre: m[1], campos: [], linea: i, doc: comentario(i) };
            s.structs.push(struct);
            pila.push({ variables: [] });
            return;
        }
        if (/^\s*end\b/.test(l)) {
            cerrar(i);
            if (pila.length === 0) { funcion = null; struct = null; }
            return;
        }
        if (struct !== null) {
            if ((m = l.match(CAMPOS)))
                for (const nombre of m[2].split(',')) struct.campos.push({ nombre: nombre.trim(), tipo: limpio(m[1]) });
            return;
        }
        if (/^\s*(elsif|else)\b/.test(l)) {
            cerrar(i);
            pila.push({ variables: [] });
            return;
        }
        if (/^\s*(if|while|for)\b/.test(l)) {
            pila.push({ variables: [] });
            if ((m = l.match(FOR)))
                variable({ nombre: m[2], tipo: limpio(m[1] || '') }, i);
            return;
        }
        if ((m = l.match(VARIABLE)))
            variable({ nombre: m[3], tipo: limpio(m[2]), constante: !!m[1] }, i);
        else if ((m = l.match(DEDUCIDA)))
            variable({ nombre: m[2], tipo: null, valor: m[3].trim(), constante: !!m[1] }, i);
    });
    return s;
}

const SIMBOLOS = {
    TOK_OPEN_PARENTHESIS: '(', TOK_CLOSE_PARENTHESIS: ')', TOK_OPEN_CORCHETE: '[', TOK_CLOSE_CORCHETE: ']',
    TOK_OPEN_LLAVE: '{', TOK_CLOSE_LLAVE: '}', TOK_DOS_PUNTOS: ':', TOK_COMA: ',', TOK_IGUAL: '=',
    TOK_END: 'end', TOK_FROM: 'from', TOK_TO: 'to', TOK_IMPORT: 'import',
    TOK_IDENTIFIER: 'un nombre', TOK_STR_LITERAL: 'un texto entre comillas', TOK_NEWLINE: 'un salto de linea',
};

function traducir(mensaje) {
    const lexico = mensaje.match(/^error lexico cerca de "(.*)"$/);
    if (lexico !== null)
        return lexico[1] === '"' || lexico[1] === "'" ? `falta cerrar las comillas: ${lexico[1]}`
             : lexico[1] === '/*' || lexico[1] === 'HH88' ? 'falta cerrar el comentario'
             : `no se entiende "${lexico[1]}"`;
    const m = mensaje.match(/^se esperaba (.+?) y se encontro (TOK_\w+) "(.*)"$/);
    if (m === null)
        return mensaje;
    const simbolo = SIMBOLOS[m[1]] || m[1].replace(/^TOK_/, '').toLowerCase();
    const esperado = simbolo.length < 3 ? `"${simbolo}"` : simbolo;
    const hay = m[2] === 'TOK_NEWLINE' ? 'se acaba la linea' : m[2] === 'TOK_EOF' ? 'se acaba el fichero' : `hay "${m[3]}"`;
    return m[2] === 'TOK_NEWLINE' || m[2] === 'TOK_EOF' ? `falta ${esperado}: ${hay}` : `aqui va ${esperado}, y ${hay}`;
}

function leerError(salida) {
    const m = salida.match(/^ERROR linea (\d+)(?: de (.+?))?: (.*)$/m);
    return m === null ? null : { linea: Number(m[1]) - 1, fichero: m[2] || null, mensaje: m[3].trim() };
}

function columnas(linea, mensaje) {
    const todo = [sangria(linea), linea.trimEnd().length];
    const citado = mensaje.match(/(?:encontro \w+|cerca de) "(.+)"$/);
    const nombre = mensaje.match(/^(?:la variable|la funcion|la const|el struct|ya hay una variable que se llama) (\w+)/) ||
                   mensaje.match(/^(\w+) (?:es|no|ya|solo|tiene|necesita|le|viene)\b/);
    const buscado = citado ? citado[1] : nombre ? nombre[1] : null;
    if (buscado === null)
        return todo;
    const escapado = buscado.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
    const p = linea.search(/^\w+$/.test(buscado) ? new RegExp(`\\b${escapado}\\b`) : new RegExp(escapado));
    return p < 0 ? todo : [p, p + buscado.length];
}

function llamadaActual(codigo) {
    let nivel = 0, argumento = 0;
    const c = enmascarar(codigo);
    for (let i = c.length - 1; i >= 0; i--) {
        if (')]}'.includes(c[i])) nivel++;
        else if ('([{'.includes(c[i])) {
            if (nivel > 0) { nivel--; continue; }
            const m = c[i] === '(' ? c.slice(0, i).match(/(\w+)\s*$/) : null;
            if (m) return { nombre: m[1], argumento };
            argumento = 0;
        }
        else if (c[i] === ',' && nivel === 0) argumento++;
    }
    return null;
}

module.exports = { trozos, abridor, enmascarar, codigoAntes, estructura, simbolos, traducir, leerError, columnas, llamadaActual };
