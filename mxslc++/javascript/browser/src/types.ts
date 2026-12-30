export type FunctionBehaviourName = 'NodeDef' | 'NodeGraph' | 'Inline' | 'Comptime';

export type OutputMode = 'preview' | 'xml';

export type ThemeMode = 'dark' | 'light';

export interface CompileSettings {
    version: string;
    reduceGraph: boolean;
    validateGraph: boolean;
    decompileHints: boolean;
    errorOnMissingGlobals: boolean;
    errorOnUnusedGlobals: boolean;
    defaultFunctionBehaviour: FunctionBehaviourName;
    entryFunction: string;
}

export const DEFAULT_COMPILE_SETTINGS: CompileSettings = {
    version: '1.39.6',
    reduceGraph: true,
    validateGraph: true,
    decompileHints: false,
    errorOnMissingGlobals: true,
    errorOnUnusedGlobals: true,
    defaultFunctionBehaviour: 'NodeDef',
    entryFunction: '',
};

export interface MacroDefinition {
    id: string;
    name: string;
    body: string;
    enabled: boolean;
}

export interface ReflectedGlobal {
    name: string;
    type: string;
    defaultValue: unknown;
}

export interface GlobalOverride {
    name: string;
    type: string;
    value: unknown;
    enabled: boolean;
    custom?: boolean;
}

export interface StructuredError {
    category: string;
    message: string;
    file?: string;
    line?: number;
}

export interface EngineCapabilities {
    macros: boolean;
    globals: boolean;
    validateGraph: boolean;
    decompileHints: boolean;
    entryFunction: boolean;
}

export interface CompileResponse {
    mtlx: string;
    globals: ReflectedGlobal[];
    functionNames: string[];
    elapsedMs: number;
}

export interface TextureAsset {
    id: string;
    path: string;
    blob: Blob;
    url: string;
    size: number;
}

export interface ExampleEntry {
    id: string;
    name: string;
    category: string;
    description: string;
    code: string;
    image?: string;
}

export interface DocEntry {
    id: string;
    title: string;
    description: string;
    sourcePath: string;
    markdown: string;
}

export interface ProblemEntry {
    source: 'compiler' | 'viewer';
    severity: 'error' | 'warning';
    category: string;
    message: string;
    line?: number;
    file?: string;
}

export interface LogEntry {
    timestamp: string;
    level: 'info' | 'success' | 'warning' | 'error';
    message: string;
}
