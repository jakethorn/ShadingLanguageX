import type {
    CompileSettings,
    EngineCapabilities,
    GlobalOverride,
    MacroDefinition,
    ReflectedFunction,
    ReflectedGlobal,
    ReflectedType,
    StructuredError,
} from '../types';

interface MxslcCompileOptions {
    version: string;
    reduceGraph: boolean;
    validateGraph?: boolean;
    decompileHints?: boolean;
    errorOnMissingGlobals: boolean;
    errorOnUnusedGlobals: boolean;
    defaultFunctionBehaviour: unknown;
    entryFunction?: string;
    addMacro?: (name: string, body?: string) => void;
    clearMacros?: () => void;
    addGlobal?: (name: string, typeOrVal: unknown, val?: unknown) => void;
    clearGlobals?: () => void;
    delete(): void;
}

interface RawReflection {
    globals?: ReflectedGlobal[];
    types?: ReflectedType[];
    functions?: ReflectedFunction[];
    // Legacy fields for pre-TypeInfo/FunctionInfo WASM builds.
    typeNames?: string[];
    functionNames?: string[];
}

interface MxslcModule {
    CompileOptions: new () => MxslcCompileOptions;
    FunctionBehaviour?: Record<string, unknown>;
    compileSlxToMtlx(source: string, opts: MxslcCompileOptions): string;
    decompileMtlxToSlx(source: string): string;
    getKeywords?: () => string[];
    reflect?: (opts?: MxslcCompileOptions) => RawReflection;
    reflectFromString?: (source: string, opts?: MxslcCompileOptions) => RawReflection;
}

type WorkerRequest =
    | { id: number; op: 'init'; libUrl: string }
    | {
          id: number;
          op: 'compile';
          source: string;
          settings: CompileSettings;
          macros: MacroDefinition[];
          globals: GlobalOverride[];
      }
    | {
          id: number;
          op: 'reflect';
          source: string;
          settings: CompileSettings;
          macros: MacroDefinition[];
      }
    | { id: number; op: 'decompile'; mtlx: string };

const TYPED_PRIMITIVES = new Set([
    'bool', 'boolean', 'int', 'integer', 'float', 'string', 'filename',
    'vec2', 'vector2', 'vec3', 'vector3', 'vec4', 'vector4',
    'color3', 'color4', 'mat3', 'matrix33', 'mat4', 'matrix44',
]);

let mx: MxslcModule | null = null;
let errorReporterDirty = false;
const legacyBuiltinFunctionsByVersion = new Map<string, Set<string>>();
let capabilities: EngineCapabilities = {
    macros: false,
    globals: false,
    validateGraph: false,
    decompileHints: false,
    entryFunction: false,
};

function flushErrorReporter(mod: MxslcModule): void {
    if (!errorReporterDirty) return;
    const clearOpts = new mod.CompileOptions();
    try {
        mod.compileSlxToMtlx('', clearOpts);
    } catch {
        // ignore
    } finally {
        clearOpts.delete();
        errorReporterDirty = false;
    }
}

function detectCapabilities(mod: MxslcModule): EngineCapabilities {
    const probe = new mod.CompileOptions();
    try {
        return {
            macros: typeof probe.addMacro === 'function',
            globals: typeof probe.addGlobal === 'function',
            validateGraph: 'validateGraph' in probe,
            decompileHints: 'decompileHints' in probe,
            entryFunction: 'entryFunction' in probe,
        };
    } finally {
        probe.delete();
    }
}

function buildOptions(
    mod: MxslcModule,
    settings: CompileSettings,
    macros: MacroDefinition[],
    globals: GlobalOverride[],
    includeGlobals: boolean,
): MxslcCompileOptions {
    const hasValueMacro = macros.some((m) => m.enabled && m.name.trim() && m.body.trim());
    if (hasValueMacro) {
        flushErrorReporter(mod);
    }

    const opts = new mod.CompileOptions();
    try {
        opts.version = settings.version;
        opts.reduceGraph = settings.reduceGraph;
        opts.errorOnMissingGlobals = false;
        opts.errorOnUnusedGlobals = false;
        if (mod.FunctionBehaviour) {
            opts.defaultFunctionBehaviour =
                mod.FunctionBehaviour[settings.defaultFunctionBehaviour] ?? mod.FunctionBehaviour.Inline;
        }

        if (capabilities.validateGraph) {
            opts.validateGraph = settings.validateGraph;
        }
        if (capabilities.decompileHints) {
            opts.decompileHints = false;
        }
        if (capabilities.entryFunction && settings.entryFunction.trim()) {
            opts.entryFunction = settings.entryFunction.trim();
        }

        if (capabilities.macros && opts.addMacro) {
            for (const macro of macros) {
                if (!macro.enabled) continue;
                const name = macro.name.trim();
                if (!name) continue;
                const body = macro.body.trim();
                if (body) {
                    opts.addMacro(name, body);
                } else {
                    opts.addMacro(name);
                }
            }
        }

        if (includeGlobals && capabilities.globals && opts.addGlobal) {
            for (const g of globals) {
                if (g.modified === false) continue;
                const name = g.name.trim();
                if (!name) continue;
                if (TYPED_PRIMITIVES.has(g.type)) {
                    opts.addGlobal(name, g.type, g.value);
                } else {
                    opts.addGlobal(name, g.value);
                }
            }
        }

        return opts;
    } catch (err) {
        errorReporterDirty = true;
        opts.delete();
        throw err;
    }
}

function serializeError(err: unknown): {
    message: string;
    name: string;
    category?: string;
    file?: string;
    line?: number;
    errors: StructuredError[];
} {
    const e = err as Record<string, unknown> | null;
    const message = (e && typeof e.message === 'string' && e.message) || String(err);
    const name = (e && typeof e.name === 'string' && e.name) || 'Error';
    const category = e && typeof e.category === 'string' ? e.category : undefined;
    const file = e && typeof e.file === 'string' ? e.file : undefined;
    const line = e && typeof e.line === 'number' ? e.line : undefined;
    const rawErrors = e && Array.isArray(e.errors) ? e.errors : [];
    const errors: StructuredError[] = rawErrors.map((item) => {
        const obj = item as Record<string, unknown>;
        return {
            category: typeof obj.category === 'string' ? obj.category : category || 'Error',
            message: typeof obj.message === 'string' ? obj.message : message,
            file: typeof obj.file === 'string' ? obj.file : undefined,
            line: typeof obj.line === 'number' ? obj.line : undefined,
        };
    });
    if (errors.length === 0) {
        errors.push({ category: category || name, message, file, line });
    }
    return { message, name, category, file, line, errors };
}

function getLegacyBuiltinFunctions(mod: MxslcModule, version: string): Set<string> {
    const cached = legacyBuiltinFunctionsByVersion.get(version);
    if (cached) return cached;
    const names = new Set<string>();
    if (typeof mod.reflect === 'function') {
        const opts = new mod.CompileOptions();
        try {
            opts.version = version;
            const base = mod.reflect(opts);
            for (const fn of base.functionNames ?? []) {
                names.add(fn);
            }
        } catch {
            // ignore
        } finally {
            opts.delete();
        }
    }
    legacyBuiltinFunctionsByVersion.set(version, names);
    return names;
}

function normalizeTypes(raw: RawReflection): ReflectedType[] {
    if (Array.isArray(raw.types)) {
        return raw.types;
    }
    return (raw.typeNames ?? []).map((name) => ({ name, scope: 'stdlib' }));
}

function normalizeFunctions(mod: MxslcModule, raw: RawReflection, version?: string): ReflectedFunction[] {
    if (Array.isArray(raw.functions)) {
        return raw.functions;
    }
    const builtins = version ? getLegacyBuiltinFunctions(mod, version) : null;
    return (raw.functionNames ?? []).map((name) => ({
        name,
        scope: builtins && !builtins.has(name) ? 'global' : 'stdlib',
    }));
}

function tryReflect(
    mod: MxslcModule,
    source: string,
    settings: CompileSettings,
    macros: MacroDefinition[],
    globals: GlobalOverride[],
): { globals: ReflectedGlobal[]; functions: ReflectedFunction[] } {
    if (typeof mod.reflectFromString !== 'function') {
        return { globals: [], functions: [] };
    }
    let reflectOpts: MxslcCompileOptions | null = null;
    try {
        reflectOpts = buildOptions(
            mod,
            { ...settings, entryFunction: '', errorOnMissingGlobals: false, errorOnUnusedGlobals: false },
            macros,
            globals,
            false,
        );
        const info = mod.reflectFromString(source, reflectOpts);
        errorReporterDirty = false;
        return {
            globals: info.globals ?? [],
            functions: normalizeFunctions(mod, info, settings.version),
        };
    } catch {
        errorReporterDirty = true;
        return { globals: [], functions: [] };
    } finally {
        reflectOpts?.delete();
    }
}

self.onmessage = async (event: MessageEvent<WorkerRequest>) => {
    const req = event.data;
    if (!req) return;

    try {
        if (req.op === 'init') {
            const ns = await import(/* @vite-ignore */ req.libUrl);
            const factory = ns.default;
            if (typeof factory !== 'function') {
                throw new Error('JsMxslc.js default export is not a factory function.');
            }
            mx = await factory({
                locateFile: (file: string) => new URL(file, req.libUrl).href,
                print: () => {},
                printErr: () => {},
            });
            capabilities = detectCapabilities(mx!);
            const baseReflect: RawReflection =
                typeof mx!.reflect === 'function' ? mx!.reflect() : { globals: [], types: [], functions: [] };
            self.postMessage({
                id: req.id,
                ok: true,
                capabilities,
                keywords: typeof mx!.getKeywords === 'function' ? mx!.getKeywords() : [],
                types: normalizeTypes(baseReflect),
                functions: normalizeFunctions(mx!, baseReflect),
            });
            return;
        }

        if (!mx) {
            throw new Error('SLX WebAssembly compiler is not initialized.');
        }

        if (req.op === 'compile') {
            const t0 = performance.now();
            // Reflect first so the Globals list and Entry Function list stay synced with the code.
            const reflected = tryReflect(mx, req.source, req.settings, req.macros, req.globals);

            // Only pass global overrides that exist in the reflected shader with matching type.
            const reflectedByName = new Map(reflected.globals.map((g) => [g.name, g]));
            const syncedGlobals = req.globals.filter((g) => {
                const rg = reflectedByName.get(g.name);
                return rg !== undefined && rg.type === g.type && g.modified !== false;
            });

            const opts = buildOptions(mx, req.settings, req.macros, syncedGlobals, true);
            try {
                const mtlx = mx.compileSlxToMtlx(req.source, opts);
                errorReporterDirty = false;
                const elapsedMs = performance.now() - t0;
                self.postMessage({
                    id: req.id,
                    ok: true,
                    mtlx,
                    globals: reflected.globals,
                    functions: reflected.functions,
                    elapsedMs,
                });
            } catch (err) {
                errorReporterDirty = true;
                self.postMessage({
                    id: req.id,
                    ok: false,
                    error: serializeError(err),
                    globals: reflected.globals,
                    functions: reflected.functions,
                });
            } finally {
                opts.delete();
            }
            return;
        }

        if (req.op === 'reflect') {
            const reflected = tryReflect(mx, req.source, req.settings, req.macros, []);
            self.postMessage({ id: req.id, ok: true, ...reflected });
            return;
        }

        if (req.op === 'decompile') {
            const t0 = performance.now();
            const slx = mx.decompileMtlxToSlx(req.mtlx);
            const elapsedMs = performance.now() - t0;
            self.postMessage({ id: req.id, ok: true, slx, elapsedMs });
            return;
        }
    } catch (err) {
        self.postMessage({ id: req.id, ok: false, error: serializeError(err) });
    }
};
