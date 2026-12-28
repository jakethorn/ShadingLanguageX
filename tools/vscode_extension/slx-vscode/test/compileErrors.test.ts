import assert from 'node:assert/strict';
import * as path from 'node:path';
import { test } from 'node:test';
import { findMissingFile, locateCompileErrors, locateDecompileError, summariseErrors } from '../src/compileErrors';
import { collectSources, type ReadSource, type SourceSet } from '../src/includes';

function readFrom(files: Record<string, string>): ReadSource {
    const resolved = new Map(Object.entries(files).map(([file, text]) => [path.resolve(file), text]));
    return (filePath) => resolved.get(path.resolve(filePath));
}

const root = path.resolve('/work/main.mxsl');
const noSources: SourceSet = { sources: [], missing: [] };

test('findMissingFile reads the path from a missing file error', () => {
    assert.equal(findMissingFile('File colors.mxsl could not be found.\nSearched paths:\ncolors.mxsl\n'), 'colors.mxsl');
    assert.equal(findMissingFile('Unexpected token: ;.'), undefined);
});

test('summariseErrors gives the first line of the first error and how many more there are', () => {
    assert.equal(summariseErrors([{ category: 'Syntax error', message: 'Unexpected token: ;.' }]), 'Unexpected token: ;.');
    const errors = [
        { category: 'IO error', message: 'File a.mxsl could not be found.\nSearched paths:\na.mxsl' },
        { category: 'Syntax error', message: 'Unexpected token: ;.' },
    ];
    assert.equal(summariseErrors(errors), 'File a.mxsl could not be found. (+1 more)');
});

test('locateCompileErrors puts an error in the compiled document on its line', () => {
    const text = 'float a = 1.0;\n    float b = nope;   \n';
    const message = 'Variable or parameterless function not defined: nope.';
    const reports = locateCompileErrors([{ category: 'Runtime error', message, line: 2 }], text, noSources);
    assert.deepEqual(reports, [{ span: { filePath: undefined, line: 1, start: 4, end: 19 }, message, category: 'Runtime error' }]);
});

test('locateCompileErrors reports every error of a compile', () => {
    const text = 'float x = ;\nfloat y = 1.0;\nfloat z = ;\n';
    const errors = [
        { category: 'Syntax error', message: 'Unexpected token: ;.', line: 1 },
        { category: 'Syntax error', message: 'Unexpected token: ;.', line: 3 },
    ];
    assert.deepEqual(
        locateCompileErrors(errors, text, noSources).map((r) => r.span.line),
        [0, 2],
    );
});

test('locateCompileErrors reports an error in a nested include in that file and on the top-level #include', () => {
    const text = 'float a = 1.0;\n#include "sub/a.mxsl"\n';
    const sourceSet = collectSources(
        root,
        text,
        [],
        readFrom({
            '/work/sub/a.mxsl': '#include "b.mxsl"\n',
            '/work/sub/b.mxsl': '\nfloat b = nope;\n',
        }),
    );
    const reports = locateCompileErrors([{ category: 'Runtime error', message: 'Bad', file: 'sub/b.mxsl', line: 2 }], text, sourceSet);
    const inFile = { filePath: path.resolve('/work/sub/b.mxsl'), line: 1, start: 0, end: 15 };
    assert.deepEqual(reports, [
        { span: inFile, message: 'Bad', category: 'Runtime error' },
        {
            span: { filePath: undefined, line: 1, start: 9, end: 21 },
            message: 'Error in included file "sub/b.mxsl": Bad',
            category: 'Runtime error',
            related: { span: inFile, message: 'Bad' },
        },
    ]);
});

test('locateCompileErrors tells included files with the same name apart', () => {
    const text = '#include "a/colors.mxsl"\n#include "b/colors.mxsl"\n';
    const sourceSet = collectSources(
        root,
        text,
        [],
        readFrom({
            '/work/a/colors.mxsl': 'float red = 1.0;\n',
            '/work/b/colors.mxsl': 'float blue = nope;\n',
        }),
    );
    const [report] = locateCompileErrors([{ category: 'Runtime error', message: 'Bad', file: 'b/colors.mxsl', line: 1 }], text, sourceSet);
    assert.equal(report.span.filePath, path.resolve('/work/b/colors.mxsl'));
});

test('locateCompileErrors puts a missing include on its directive', () => {
    const text = 'float a = 1.0;\n#include "gone.mxsl"\n';
    const sourceSet = collectSources(root, text, [], readFrom({}));
    const message = 'File gone.mxsl could not be found.\nSearched paths:\ngone.mxsl\n';
    const [report] = locateCompileErrors([{ category: 'IO error', message, line: 2 }], text, sourceSet);
    assert.deepEqual(report.span, { filePath: undefined, line: 1, start: 9, end: 20 });
    assert.match(report.message, /^Cannot find "gone.mxsl"/);
});

test('locateCompileErrors puts a missing include in an included file on both directives', () => {
    const text = '#include "a.mxsl"\n';
    const sourceSet = collectSources(root, text, [], readFrom({ '/work/a.mxsl': '\n#include "gone.mxsl"\n' }));
    const error = { category: 'IO error', message: 'File gone.mxsl could not be found.\n', file: 'a.mxsl', line: 2 };
    assert.deepEqual(
        locateCompileErrors([error], text, sourceSet).map((r) => r.span),
        [
            { filePath: path.resolve('/work/a.mxsl'), line: 1, start: 9, end: 20 },
            { filePath: undefined, line: 0, start: 9, end: 17 },
        ],
    );
});

test('locateCompileErrors falls back to the first line for errors without a location', () => {
    const error = { category: 'Configuration error', message: 'MaterialX version 9.9.9 libraries could not be found.' };
    const [report] = locateCompileErrors([error], '  #version 9.9.9\n', noSources);
    assert.deepEqual(report.span, { filePath: undefined, line: 0, start: 2, end: 16 });
});

test('locateDecompileError uses the character offset of an XML parse error', () => {
    const text = '<?xml version="1.0"?>\n<materialx version="1.39">\n  </addx>\n</materialx>\n';
    const offset = text.indexOf('addx');
    const error = { category: 'Decompile error', message: `XML parse error (Start-end tags mismatch at character ${offset})` };
    const report = locateDecompileError(error, text);
    assert.deepEqual(report.span, { filePath: undefined, line: 2, start: 2, end: 9 });
});
