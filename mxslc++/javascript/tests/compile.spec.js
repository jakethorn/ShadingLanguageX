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
});
