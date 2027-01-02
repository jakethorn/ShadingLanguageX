import { test, expect } from '@playwright/test';
import { catchError, loadMxslc } from './testHelpers.js';

test.describe('Compile (SLX -> MTLX)', () =>
{
    let mx;

    test.beforeAll(async () =>
    {
        mx = await loadMxslc();
    });

    test('compiles an SLX string to a valid MTLX document', () =>
    {
        const opts = new mx.CompileOptions();
        const slx = 'float z = add(1.0, 2.0);';
        const mtlx = mx.compileSlxToMtlx(slx, opts);
        opts.delete();

        expect(mtlx).toContain('<materialx');
    });

    test('produces nodes when graph reduction is disabled', () =>
    {
        const opts = new mx.CompileOptions();
        opts.reduceGraph = false;

        const mtlx = mx.compileSlxToMtlx('float z = add(1.0, 2.0);', opts);

        expect(mtlx).toContain('<materialx');
        expect(mtlx).toContain('name="z"');

        opts.delete();
    });

    test('compiles functions with the default function behaviour', () =>
    {
        const source = 'float twice(float x) { return x * 2.0; }\nfloat y = twice(texcoord<vec2>().x);';
        const opts = new mx.CompileOptions();
        expect(opts.defaultFunctionBehaviour).toBe(mx.FunctionBehaviour.NodeDef);
        expect(mx.compileSlxToMtlx(source, opts)).toContain('<nodedef');

        opts.defaultFunctionBehaviour = mx.FunctionBehaviour.Inline;
        expect(mx.compileSlxToMtlx(source, opts)).not.toContain('<nodedef');

        opts.delete();
    });

    test('compiles a surface material to nodes with default options', () =>
    {
        const slx = [
            'standard_surface(',
            '    normal = vec3{1, 0, 0}',
            ');',
        ].join('\n');

        const opts = new mx.CompileOptions();
        const mtlx = mx.compileSlxToMtlx(slx, opts);
        opts.delete();

        expect(mtlx).toContain('<materialx');
        expect(mtlx).toContain('standard_surface');
    });

    test('supports configuring CompileOptions', () =>
    {
        const opts = new mx.CompileOptions();
        opts.version = '1.39.6';
        opts.errorOnMissingGlobals = false;
        opts.errorOnUnusedGlobals = false;

        const mtlx = mx.compileSlxToMtlx('float z = add(1.0, 2.0);', opts);

        expect(mtlx).toContain('<materialx');

        opts.delete();
    });

    test('throws when the SLX source is invalid', () =>
    {
        const opts = new mx.CompileOptions();
        expect(() => mx.compileSlxToMtlx('float = ;', opts)).toThrow();
        opts.delete();
    });

    test('lists every error with its category, message and line', () =>
    {
        const opts = new mx.CompileOptions();
        const error = catchError(() => mx.compileSlxToMtlx('float x = ;\nfloat y = 1.0;\nfloat z = ;\n', opts));
        opts.delete();

        expect(error.name).toBe('CompileError');
        expect(error.message).toContain('-- Syntax error');
        expect(error.errors).toEqual([
            { category: 'Syntax error', message: 'Unexpected token: ;.', line: 1 },
            { category: 'Syntax error', message: 'Unexpected token: ;.', line: 3 },
        ]);
    });

    test('names the in-memory source that an error is in', () =>
    {
        const opts = new mx.CompileOptions();
        opts.addSource('sub/lib.mxsl', '\nfloat b = nope;\n');
        const error = catchError(() => mx.compileSlxToMtlx('#include "sub/lib.mxsl"\n', opts));
        opts.delete();

        expect(error.category).toBe('Runtime error');
        expect(error.file).toBe('sub/lib.mxsl');
        expect(error.line).toBe(2);
        expect(error.errors).toEqual([
            { category: 'Runtime error', message: 'Variable or parameterless function not defined: nope.', file: 'sub/lib.mxsl', line: 2 },
        ]);
    });

    test('supports preprocessor macros on CompileOptions', () =>
    {
        const source = [
            '#ifdef USE_BLUE',
            'color3 c = color3{0, 0, 1};',
            '#else',
            'color3 c = color3{1, 0, 0};',
            '#endif',
            'float scale = SCALE;',
            'surfaceshader s = standard_surface(base_color = c * scale);',
            'material m = surfacematerial(s);',
        ].join('\n');

        const opts = new mx.CompileOptions();
        opts.addMacro('USE_BLUE');
        opts.addMacro('SCALE', '0.5');
        const mtlx = mx.compileSlxToMtlx(source, opts);
        expect(mtlx).toContain('0, 0, 0.5');

        opts.removeMacro('USE_BLUE');
        const mtlxRed = mx.compileSlxToMtlx(source, opts);
        expect(mtlxRed).toContain('0.5, 0, 0');

        opts.clearMacros();
        expect(() => mx.compileSlxToMtlx(source, opts)).toThrow();
        opts.delete();
    });

    test('supports inferred and typed globals on CompileOptions', () =>
    {
        const source = [
            'global float rough;',
            'global int count;',
            'global bool enabled;',
            'global color3 tint;',
            'global filename tex;',
            'float f = if (enabled) { rough } else { 0.0 };',
            'int steps = count;',
            'color3 img = image<color3>(tex);',
            'surfaceshader s = standard_surface(base_color = img * tint, specular_roughness = f);',
            'material m = surfacematerial(s);',
        ].join('\n');

        const opts = new mx.CompileOptions();
        opts.addGlobal('rough', 'float', 0.25);
        opts.addGlobal('count', 'integer', 2);
        opts.addGlobal('enabled', 'boolean', true);
        opts.addGlobal('tint', 'color3', [0.2, 0.4, 0.8]);
        opts.addGlobal('tex', 'filename', 'albedo.png');

        const mtlx = mx.compileSlxToMtlx(source, opts);
        expect(mtlx).toContain('albedo.png');
        expect(mtlx).toContain('0.25');
        expect(mtlx).toContain('0.2, 0.4, 0.8');

        opts.clearGlobals();
        expect(() => mx.compileSlxToMtlx(source, opts)).toThrow();
        opts.delete();
    });

    test('supports inferred globals without explicit type', () =>
    {
        const source = [
            'global float factor;',
            'global vec3 offset;',
            'vec3 v = position() + offset * factor;',
        ].join('\n');

        const opts = new mx.CompileOptions();
        opts.reduceGraph = false;
        opts.addGlobal('factor', 2.5);
        opts.addGlobal('offset', [1, 2, 3]);

        const mtlx = mx.compileSlxToMtlx(source, opts);
        expect(mtlx).toContain('2.5');
        expect(mtlx).toContain('1, 2, 3');
        opts.delete();
    });

    test('supports validateGraph, decompileHints and entryFunction', () =>
    {
        const source = [
            'material custom_entry() {',
            '    surfaceshader s = standard_surface(base_color = color3{0.1, 0.2, 0.3});',
            '    return surfacematerial(s);',
            '}',
        ].join('\n');

        const opts = new mx.CompileOptions();
        opts.validateGraph = true;
        opts.decompileHints = true;
        opts.entryFunction = 'custom_entry';

        expect(opts.validateGraph).toBe(true);
        expect(opts.decompileHints).toBe(true);
        expect(opts.entryFunction).toBe('custom_entry');

        const mtlx = mx.compileSlxToMtlx(source, opts);
        expect(mtlx).toContain('0.1, 0.2, 0.3');
        opts.delete();
    });
});
