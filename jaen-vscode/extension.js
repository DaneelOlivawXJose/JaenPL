'use strict';
const vscode = require('vscode');
const { execFile } = require('child_process');
const a = require('./analisis');
const { formatear } = require('./formato');

const ESPERA = 300;
const TIPOS = ['u8', 'u16', 'u32', 'u64', 'i8', 'i16', 'i32', 'i64', 'f32', 'f64', 'bool', 'char', 'str', 'void'];
const PALABRAS = ['elsif', 'else', 'end', 'ret', 'break', 'continue', 'const', 'import', 'export', 'true', 'false', 'inf'];
const NUMEROS = TIPOS.slice(0, 12);

const parametro = (tipo, nombre) => ({ tipo, nombre, modificable: false });
const INCLUIDAS = [
    { nombre: 'out', tipo: 'void', parametros: [parametro('', 'valores...')], doc: 'Escribe por pantalla. Dentro de un texto, {x} pone el valor de x.' },
    { nombre: 'len', tipo: 'i32', parametros: [parametro('', 'v'), parametro('', 'dimension')], doc: 'Tamano de un array, de una de sus dimensiones o de un texto.' },
    { nombre: 'redim', tipo: 'void', parametros: [parametro('', 'v'), parametro('', '[tamanos]')], doc: 'Cambia el tamano de un array de tamano variable.' },
    { nombre: 'a_str', tipo: 'str', parametros: [parametro('char[]', 'v')], doc: 'Crea un texto con las letras de un char[].' },
    ...NUMEROS.map(t => ({ nombre: `a_${t}`, tipo: t, parametros: [parametro('', 'x')], doc: `Convierte un numero a ${t}.` })),
];

const BLOQUES = {
    if: 'if ${1:condicion}:\n\t$0\nend',
    while: 'while ${1:condicion}:\n\t$0\nend',
    for: 'for ${1:i} from ${2:0} to ${3:n}:\n\t$0\nend',
    struct: 'struct ${1:Nombre}:\n\t$0\nend',
    main: 'i32 main():\n\t$0\n\tret 0\nend',
};

const firma = f => `${f.tipo} ${f.nombre}(${f.parametros.map(textoParametro).join(', ')})`;
const textoParametro = p => `${p.modificable ? '*' : ''}${p.tipo} ${p.nombre}`.trim();

function uriImport(uri, ruta) {
    const conExtension = ruta.endsWith('.jaen') ? ruta : ruta + '.jaen';
    if (!conExtension.startsWith('/'))
        return vscode.Uri.joinPath(uri, '..', conExtension);
    const distro = /^wsl(\.localhost|\$)$/i.test(uri.authority) ? '/' + uri.path.split('/')[1] : '';
    return uri.with({ path: distro + conExtension });
}

async function leer(uri) {
    const abierto = vscode.workspace.textDocuments.find(d => d.uri.toString() === uri.toString());
    if (abierto !== undefined)
        return abierto.getText();
    try {
        return Buffer.from(await vscode.workspace.fs.readFile(uri)).toString('utf8');
    } catch {
        return null;
    }
}

async function visibles(doc) {
    const propio = a.simbolos(doc.getText());
    const v = { propio, funciones: [...propio.funciones], structs: [...propio.structs], variables: [...propio.variables],
                todosStructs: [...propio.structs] };
    const textos = await Promise.all(propio.imports.map(i => leer(uriImport(doc.uri, i.ruta))));
    textos.forEach((texto, i) => {
        if (texto === null)
            return;
        const s = a.simbolos(texto), de = propio.imports[i].ruta;
        const suyos = lista => lista.filter(x => s.exports.includes(x.nombre)).map(x => ({ ...x, de }));
        v.funciones.push(...suyos(s.funciones));
        v.structs.push(...suyos(s.structs));
        v.variables.push(...suyos(s.variables.filter(x => x.global && x.constante)));
        v.todosStructs.push(...s.structs);
    });
    return v;
}

const enAlcance = (x, linea) => x.de !== undefined || x.global || (x.linea <= linea && linea <= x.hasta);

function tipoDe(v, nombre, linea, vueltas = 0) {
    const x = v.variables.filter(y => y.nombre === nombre && enAlcance(y, linea)).pop();
    if (x === undefined || vueltas > 5)
        return null;
    if (x.tipo !== null)
        return x.tipo;
    let m;
    if ((m = x.valor.match(/^(\w+)\s*\(/))) {
        const f = [...v.funciones, ...INCLUIDAS].find(y => y.nombre === m[1]);
        return f === undefined ? null : f.tipo;
    }
    if ((m = x.valor.match(/^(\w+)$/)) && !/^\d/.test(m[1]))
        return tipoDe(v, m[1], x.linea - 1, vueltas + 1);
    return null;
}

function camposDe(v, cadena, linea) {
    const partes = cadena.split('.').slice(0, -1);
    let tipo = null, campos = null;
    for (const [i, parte] of partes.entries()) {
        const nombre = parte.match(/^\w+/)[0];
        tipo = i === 0 ? tipoDe(v, nombre, linea) : (campos.find(c => c.nombre === nombre) || { tipo: null }).tipo;
        if (tipo === null)
            return [];
        if (parte.includes('['))
            tipo = tipo.replace(/\s*\[.*$/, '');
        const m = tipo.match(/^struct (\w+)$/);
        const s = m && v.todosStructs.find(x => x.nombre === m[1]);
        if (!s)
            return [];
        campos = s.campos;
    }
    return campos;
}

const Clase = vscode.CompletionItemKind;

function item(nombre, clase, detalle, x = {}) {
    const i = new vscode.CompletionItem({ label: nombre, description: x.de }, clase);
    i.detail = detalle;
    if (x.doc) i.documentation = x.doc;
    i.sortText = clase === Clase.Keyword || clase === Clase.Snippet ? `2${nombre}` : `1${nombre}`;
    return i;
}

function itemFuncion(f) {
    const i = item(f.nombre, Clase.Function, firma(f), f);
    i.insertText = new vscode.SnippetString(f.parametros.length === 0 ? `${f.nombre}()` : `${f.nombre}($0)`);
    if (f.parametros.length > 0)
        i.command = { command: 'editor.action.triggerParameterHints', title: '' };
    return i;
}

async function rutas(doc, escrito) {
    const carpeta = escrito.slice(0, escrito.lastIndexOf('/') + 1);
    let lista;
    try {
        lista = await vscode.workspace.fs.readDirectory(vscode.Uri.joinPath(doc.uri, '..', carpeta));
    } catch {
        return [];
    }
    const propio = vscode.Uri.joinPath(doc.uri, '..', carpeta);
    return lista.filter(([nombre]) => !nombre.startsWith('.')).flatMap(([nombre, tipo]) => {
        if (tipo & vscode.FileType.Directory)
            return [item(nombre, Clase.Folder, 'carpeta')];
        if (!nombre.endsWith('.jaen') || vscode.Uri.joinPath(propio, nombre).toString() === doc.uri.toString())
            return [];
        return [item(nombre.slice(0, -5), Clase.File, nombre)];
    });
}

async function sugerir(doc, pos) {
    const linea = doc.lineAt(pos).text.slice(0, pos.character);
    const ruta = linea.match(/^\s*import\s+"([^"]*)$/);
    if (ruta !== null)
        return rutas(doc, ruta[1]);

    const codigo = a.codigoAntes(doc.getText(), doc.offsetAt(pos));
    if (codigo === null || /(^|[^\w.])\d[\w.]*$/.test(codigo))
        return [];

    const v = await visibles(doc);
    const cadena = codigo.match(/((?:\w+(?:\[[^[\]]*\])?\.)+)\w*$/);
    if (cadena !== null)
        return camposDe(v, cadena[1], pos.line).map(c => item(c.nombre, Clase.Field, c.tipo));
    if (/\bstruct\s+\w*$/.test(codigo))
        return v.structs.map(s => item(s.nombre, Clase.Struct, `struct ${s.nombre}`, s));
    if (/^\s*export\b/.test(codigo)) {
        const p = v.propio;
        return [...p.funciones.filter(f => f.nombre !== 'main').map(f => item(f.nombre, Clase.Function, firma(f), f)),
                ...p.structs.map(s => item(s.nombre, Clase.Struct, `struct ${s.nombre}`, s)),
                ...p.variables.filter(x => x.global && x.constante).map(x => item(x.nombre, Clase.Constant, x.tipo || '', x))]
            .filter(i => !p.exports.includes(i.label.label));
    }
    if (/(^|[(,]|\bconst|\bfor)\s*\*?\s*(struct\s+\w+|[uif]\d+|bool|char|str|void)(\s*\[[^\]]*\])?\s+\w*$/.test(codigo))
        return [];

    const variables = new Map();
    for (const x of v.variables)
        if (enAlcance(x, pos.line) && !(x.linea === pos.line && !x.parametro && x.de === undefined))
            variables.set(x.nombre, x);
    const lista = [
        ...[...variables.values()].map(x => item(x.nombre, x.constante ? Clase.Constant : Clase.Variable,
                                                 `${x.constante ? 'const ' : ''}${x.tipo || tipoDe(v, x.nombre, pos.line) || ''}`, x)),
        ...v.funciones.filter(f => f.nombre !== 'main').map(itemFuncion),
        ...INCLUIDAS.map(itemFuncion),
        ...TIPOS.map(t => item(t, Clase.Keyword, 'tipo')),
        ...PALABRAS.map(p => item(p, Clase.Keyword, '')),
    ];
    if (/^\s*\w*$/.test(codigo)) {
        for (const [nombre, cuerpo] of Object.entries(BLOQUES)) {
            const i = item(nombre, Clase.Snippet, `${nombre} … end`);
            i.insertText = new vscode.SnippetString(cuerpo);
            lista.push(i);
        }
    } else {
        lista.push(item('struct', Clase.Keyword, ''));
    }
    return lista;
}

async function ayudaLlamada(doc, pos) {
    const codigo = a.codigoAntes(doc.getText(), doc.offsetAt(pos));
    const llamada = codigo === null ? null : a.llamadaActual(codigo);
    if (llamada === null)
        return null;
    const f = [...(await visibles(doc)).funciones, ...INCLUIDAS].find(x => x.nombre === llamada.nombre);
    if (f === undefined || f.linea === pos.line && f.de === undefined)
        return null;

    const info = new vscode.SignatureInformation(firma(f), f.doc);
    info.parameters = f.parametros.map(p => new vscode.ParameterInformation(textoParametro(p)));
    const ayuda = new vscode.SignatureHelp();
    ayuda.signatures = [info];
    ayuda.activeSignature = 0;
    ayuda.activeParameter = f.nombre === 'out' ? 0 : llamada.argumento;
    return ayuda;
}

async function informacion(doc, pos) {
    const rango = doc.getWordRangeAtPosition(pos, /[A-Za-z_]\w*/);
    if (rango === undefined || a.codigoAntes(doc.getText(), doc.offsetAt(pos)) === null)
        return null;
    const nombre = doc.getText(rango), v = await visibles(doc);
    if (doc.lineAt(pos).text[rango.start.character - 1] === '.')
        return null;

    let x = [...v.funciones, ...INCLUIDAS].find(f => f.nombre === nombre), codigo;
    if (x !== undefined)
        codigo = firma(x);
    else if ((x = v.structs.find(s => s.nombre === nombre)) !== undefined)
        codigo = [`struct ${nombre}:`, ...x.campos.map(c => `    ${c.tipo} ${c.nombre}`), 'end'].join('\n');
    else if ((x = v.variables.filter(y => y.nombre === nombre && enAlcance(y, pos.line)).pop()) !== undefined)
        codigo = `${x.constante ? 'const ' : ''}${tipoDe(v, nombre, pos.line) || ''} ${nombre}`;
    else
        return null;

    const md = new vscode.MarkdownString().appendCodeblock(codigo.trim(), 'jaen');
    if (x.doc) md.appendText(x.doc);
    if (x.de) md.appendText(`\nimportado de ${x.de}`);
    return new vscode.Hover(md, rango);
}

const sangria = opciones => opciones.insertSpaces === false ? '\t' : ' '.repeat(Number(opciones.tabSize) || 4);

function cambios(doc, opciones) {
    const nuevo = formatear(doc.getText(), sangria(opciones));
    if (nuevo === null) {
        vscode.window.setStatusBarMessage('Jaén: arregla antes los errores de : , end o comillas para poder formatear', 5000);
        return [];
    }
    if (nuevo === doc.getText().replace(/\r\n/g, '\n'))
        return [];
    return [vscode.TextEdit.replace(new vscode.Range(0, 0, doc.lineCount, 0), nuevo)];
}

async function formatearEditor(editor) {
    const doc = editor.document;
    const [cambio] = cambios(doc, editor.options);
    if (cambio === undefined)
        return;
    const letras = doc.getText(new vscode.Range(new vscode.Position(0, 0), editor.selection.active)).replace(/\s/g, '').length;
    if (!await editor.edit(e => e.replace(cambio.range, cambio.newText)))
        return;
    const texto = doc.getText();
    let i = 0;
    for (let n = 0; n < letras && i < texto.length; i++)
        if (!/\s/.test(texto[i])) n++;
    const pos = doc.positionAt(i);
    editor.selection = new vscode.Selection(pos, pos);
    editor.revealRange(editor.selection);
}

function orden(uri) {
    const ruta = uri.scheme === 'file' ? uri.fsPath : '/sin_guardar.jaen';
    const gjaen = vscode.workspace.getConfiguration('jaen').get('gjaen') || 'gjaen';
    const bash = ['bash', '-lc', '"$0" --comprobar "$1"', gjaen];
    if (process.platform !== 'win32')
        return [bash[0], [...bash.slice(1), ruta]];

    const wsl = ruta.match(/^\\\\wsl(?:\.localhost|\$)\\([^\\]+)(\\.*)$/i);
    const disco = ruta.match(/^([a-z]):(\\.*)$/i);
    const enLinux = wsl ? wsl[2].replace(/\\/g, '/')
                  : disco ? `/mnt/${disco[1].toLowerCase()}${disco[2].replace(/\\/g, '/')}` : '/sin_guardar.jaen';
    return ['wsl.exe', [...(wsl ? ['-d', wsl[1]] : []), '--exec', ...bash, enLinux]];
}

let avisado = false;

function compilar(uri, texto) {
    return new Promise(resolve => {
        const [programa, args] = orden(uri);
        const hijo = execFile(programa, args, { timeout: 8000, windowsHide: true }, (error, salida) => {
            if (error && (error.code === 'ENOENT' || error.code === 127) && !avisado) {
                avisado = true;
                vscode.window.showWarningMessage('Jaén: no encuentro gjaen. Ejecuta ./instalar.sh, o pon su ruta en el ajuste jaen.gjaen.');
            }
            resolve(a.leerError(salida || ''));
        });
        hijo.stdin.on('error', () => {});
        hijo.stdin.end(texto);
    });
}

function diagnostico(doc, linea, mensaje, original) {
    let n = Math.min(Math.max(linea, 0), doc.lineCount - 1);
    while (n > 0 && doc.lineAt(n).text.trim() === '') n--;
    const [ini, fin] = a.columnas(doc.lineAt(n).text, original || mensaje);
    const d = new vscode.Diagnostic(new vscode.Range(n, ini, n, Math.max(fin, ini + 1)), mensaje, vscode.DiagnosticSeverity.Error);
    d.source = 'jaen';
    return d;
}

async function errores(doc) {
    const texto = doc.getText();
    const basicos = a.estructura(texto);
    const lista = basicos.map(e => diagnostico(doc, e.linea, e.mensaje));

    const e = await compilar(doc.uri, texto);
    if (e === null)
        return lista;
    const s = a.simbolos(texto);
    if (e.fichero === null && e.mensaje === 'falta la funcion i32 main()' && s.exports.length > 0)
        return lista;
    if (e.fichero !== null) {
        const i = s.imports.find(x => x.ruta === e.fichero);
        lista.push(diagnostico(doc, i ? i.linea : 0, `en ${e.fichero}, linea ${e.linea + 1}: ${a.traducir(e.mensaje)}`));
    }
    else if (basicos.length === 0 || e.linea < basicos[0].linea)
        lista.push(diagnostico(doc, e.linea, a.traducir(e.mensaje), e.mensaje));
    return lista;
}

function activate(contexto) {
    const coleccion = vscode.languages.createDiagnosticCollection('jaen');
    const alFinal = vscode.window.createTextEditorDecorationType({
        after: { margin: '0 0 0 2em', color: new vscode.ThemeColor('editorError.foreground'), fontStyle: 'italic' },
    });
    const pendientes = new Map();
    const esJaen = doc => doc.languageId === 'jaen' && ['file', 'untitled', 'vscode-remote'].includes(doc.uri.scheme);

    const pintar = editor => {
        if (!esJaen(editor.document))
            return;
        const activo = vscode.workspace.getConfiguration('jaen').get('erroresEnLinea');
        const porLinea = new Map();
        for (const d of activo ? coleccion.get(editor.document.uri) || [] : [])
            if (!porLinea.has(d.range.start.line)) porLinea.set(d.range.start.line, d.message);
        editor.setDecorations(alFinal, [...porLinea].filter(([n]) => n < editor.document.lineCount).map(([n, mensaje]) => ({
            range: editor.document.lineAt(n).range,
            renderOptions: { after: { contentText: mensaje } },
        })));
    };
    const comprobar = (doc, espera) => {
        if (!esJaen(doc))
            return;
        const clave = doc.uri.toString();
        clearTimeout(pendientes.get(clave));
        pendientes.set(clave, setTimeout(async () => {
            const version = doc.version;
            const lista = await errores(doc);
            if (doc.isClosed || doc.version !== version)
                return;
            coleccion.set(doc.uri, lista);
            vscode.window.visibleTextEditors.filter(e => e.document === doc).forEach(pintar);
        }, espera));
    };
    const todos = espera => vscode.workspace.textDocuments.forEach(d => comprobar(d, espera));

    const incluidas = { language: 'jaen' };
    contexto.subscriptions.push(coleccion, alFinal,
        vscode.workspace.onDidOpenTextDocument(d => comprobar(d, 0)),
        vscode.workspace.onDidChangeTextDocument(e => comprobar(e.document, ESPERA)),
        vscode.workspace.onDidSaveTextDocument(d => { if (esJaen(d)) todos(0); }),
        vscode.workspace.onDidCloseTextDocument(d => {
            clearTimeout(pendientes.get(d.uri.toString()));
            pendientes.delete(d.uri.toString());
            coleccion.delete(d.uri);
        }),
        vscode.workspace.onDidChangeConfiguration(e => { if (e.affectsConfiguration('jaen')) todos(0); }),
        vscode.window.onDidChangeVisibleTextEditors(lista => lista.forEach(pintar)),
        vscode.languages.registerCompletionItemProvider(incluidas, { provideCompletionItems: sugerir }, '.', '{', '"', '/'),
        vscode.languages.registerDocumentFormattingEditProvider(incluidas, { provideDocumentFormattingEdits: cambios }),
        vscode.commands.registerTextEditorCommand('jaen.formatear', formatearEditor),
        vscode.languages.registerSignatureHelpProvider(incluidas, { provideSignatureHelp: ayudaLlamada }, '(', ','),
        vscode.languages.registerHoverProvider(incluidas, { provideHover: informacion }));
    todos(0);
}

module.exports = { activate, deactivate() {} };
