import { test, expect } from '@playwright/test';
import { loadMxslc } from './testHelpers.js';

test.describe('Keywords and reflection', () =>
{
    let mx;

    test.beforeAll(async () =>
    {
        mx = await loadMxslc();
    });

    test('returns the SLX keywords', () =>
    {
        const keywords = mx.getKeywords();

        expect(Array.isArray(keywords)).toBe(true);
        expect(keywords).toContain('if');
        expect(keywords).toContain('node');
        expect(keywords).toContain('xor');
    });

    test('reflects the types', () =>
    {
        const types = mx.reflect().types;

        expect(types).toContainEqual({ name: 'vector3', scope: 'mtlx_stdlib' });
        expect(types).toContainEqual({ name: 'vec3', scope: 'mxsl_stdlib' });
        expect(types).toContainEqual({ name: 'void', scope: 'mxsl_stdlib' });
        expect(types.map((t) => t.name)).not.toContain('float3');
    });

    test('reflects the functions', () =>
    {
        const functions = mx.reflect().functions;
        const keys = functions.map((f) => `${f.name}:${f.scope}`);

        expect(new Set(keys).size).toBe(keys.length);
        expect(functions).toContainEqual({ name: 'add', scope: 'mtlx_stdlib' });
        expect(functions).toContainEqual({ name: 'standard_surface', scope: 'mtlx_stdlib' });
        expect(functions).toContainEqual({ name: 'combine', scope: 'mxsl_stdlib' });
        expect(functions.map((f) => f.name)).not.toContain('and');
        expect(functions.map((f) => f.name)).not.toContain('__add__');
    });

    test('reflects the functions of a MaterialX version', () =>
    {
        const opts = new mx.CompileOptions();
        opts.version = '1.38.10';
        const functions = mx.reflect(opts).functions;
        opts.delete();

        expect(functions).toContainEqual({ name: 'add', scope: 'mtlx_stdlib' });
        expect(functions.map((f) => f.name)).not.toContain('hextiledimage');
    });

    test('reflects the types and functions of a source', () =>
    {
        const source = [
            'class Light { vec3 pos; }',
            'using vector3 = float;',
            'float add(float a, float b) { return a - b; }',
            'float brighten(float x) { return x * 2.0; }',
            'float brighten(float x, float s) { return x * s; }',
        ].join('\n');
        const reflection = mx.reflectFromString(source);

        expect(reflection.types).toContainEqual({ name: 'Light', scope: 'global' });
        expect(reflection.types).toContainEqual({ name: 'vector3', scope: 'global' });
        expect(reflection.types).toContainEqual({ name: 'vector3', scope: 'mtlx_stdlib' });
        expect(reflection.functions).toContainEqual({ name: 'brighten', scope: 'global' });
        expect(reflection.functions.filter((f) => f.name === 'brighten')).toHaveLength(1);
        expect(reflection.functions).toContainEqual({ name: 'add', scope: 'global' });
        expect(reflection.functions).toContainEqual({ name: 'add', scope: 'mtlx_stdlib' });
    });

    test('reflects no globals without source', () =>
    {
        expect(mx.reflect().globals).toEqual([]);
    });

    test('reflects the globals of a source', () =>
    {
        const source = `
global float roughness = 0.25;
global color3 tint;
global matrix33 transform;
global float u = texcoord<vec2>().x;
`;
        const globals = mx.reflectFromString(source).globals;

        expect(globals).toEqual([
            { name: 'roughness', type: 'float', defaultValue: 0.25 },
            { name: 'tint', type: 'color3', defaultValue: [0, 0, 0] },
            { name: 'transform', type: 'matrix33', defaultValue: [[0, 0, 0], [0, 0, 0], [0, 0, 0]] },
            { name: 'u', type: 'float', defaultValue: null },
        ]);
    });

    test('reflects a source with compile options', () =>
    {
        const opts = new mx.CompileOptions();
        opts.addSource('values.mxsl', 'global int count = 3;');
        const globals = mx.reflectFromString('#include "values.mxsl"\n', opts).globals;
        opts.delete();

        expect(globals).toEqual([{ name: 'count', type: 'integer', defaultValue: 3 }]);
    });

    test('throws a CompileError for invalid source', () =>
    {
        expect(() => mx.reflectFromString('float x = ;')).toThrow(expect.objectContaining({ name: 'CompileError' }));
    });
});
