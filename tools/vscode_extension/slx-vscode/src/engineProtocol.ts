// Messages exchanged between the extension and the engine worker thread.

export type FunctionBehaviour = 'nodedef' | 'nodegraph' | 'inline' | 'comptime';

export interface CompileSettings {
    materialxVersion: string;
    reduceGraph: boolean;
    defaultFunctionBehaviour: FunctionBehaviour;
    errorOnMissingGlobals: boolean;
}

export interface InMemorySource {
    key: string;
    text: string;
}

export interface CompileRequest {
    id: number;
    kind: 'compile';
    source: string;
    sources: InMemorySource[];
    settings: CompileSettings;
}

export interface DecompileRequest {
    id: number;
    kind: 'decompile';
    source: string;
}

export type EngineRequest = CompileRequest | DecompileRequest;

export interface EngineSuccess {
    kind: 'result';
    id: number;
    ok: true;
    output: string;
}

/** An error the compiler reported, see ShadingLanguageXError in mxslc++. */
export interface CompileErrorInfo {
    /** E.g. "Syntax error", or empty for an error the compiler did not categorise. */
    category: string;
    /** The error text, without the header and the source lines the compiler adds to errorMessage. */
    message: string;
    /** Key of the in-memory source the error is in, or undefined for the source being compiled. */
    file?: string;
    /** 1-based line, or undefined when the compiler gave none. */
    line?: number;
}

export interface EngineFailure {
    kind: 'result';
    id: number;
    ok: false;
    errorName: string;
    errorMessage: string;
    /** Each error the compiler reported, or undefined if it failed in another way. */
    errors?: CompileErrorInfo[];
}

/** Text the compiler printed while handling a request, from `print` statements (stdout) or warnings (stderr). */
export interface EngineLog {
    kind: 'log';
    id: number;
    stream: 'stdout' | 'stderr';
    text: string;
}

export type EngineMessage = EngineSuccess | EngineFailure | EngineLog;

export interface EngineWorkerData {
    /** Folder holding JsMxslc.mjs, JsMxslc.wasm and JsMxslc.data. */
    libDir: string;
}

/** Error name used when the WebAssembly module could not be loaded. */
export const ENGINE_LOAD_ERROR = 'EngineLoadError';
