import type {
    CompileResponse,
    CompileSettings,
    EngineCapabilities,
    GlobalOverride,
    MacroDefinition,
    ReflectedFunction,
    ReflectedGlobal,
    ReflectedType,
    StructuredError,
} from '../types';

export class SlxCompileError extends Error {
    readonly errors: StructuredError[];
    readonly category?: string;
    readonly line?: number;
    readonly file?: string;
    readonly globals: ReflectedGlobal[];
    readonly functions: ReflectedFunction[];

    constructor(payload: {
        message: string;
        name?: string;
        category?: string;
        file?: string;
        line?: number;
        errors: StructuredError[];
        globals?: ReflectedGlobal[];
        functions?: ReflectedFunction[];
    }) {
        super(payload.message);
        this.name = payload.name || 'CompileError';
        this.category = payload.category;
        this.file = payload.file;
        this.line = payload.line;
        this.errors = payload.errors;
        this.globals = payload.globals ?? [];
        this.functions = payload.functions ?? [];
    }
}

export interface EngineInitInfo {
    capabilities: EngineCapabilities;
    keywords: string[];
    types: ReflectedType[];
    functions: ReflectedFunction[];
}

interface PendingCall {
    resolve: (value: any) => void;
    reject: (reason: unknown) => void;
}

export class MxslcEngineClient {
    private worker: Worker | null = null;
    private initPromise: Promise<EngineInitInfo> | null = null;
    private initInfo: EngineInitInfo | null = null;
    private nextId = 1;
    private pending = new Map<number, PendingCall>();
    private libUrl = '';

    get isReady(): boolean {
        return this.initInfo !== null;
    }

    get capabilities(): EngineCapabilities {
        return (
            this.initInfo?.capabilities ?? {
                macros: false,
                globals: false,
                validateGraph: false,
                decompileHints: false,
                entryFunction: false,
            }
        );
    }

    init(libUrl: string): Promise<EngineInitInfo> {
        this.libUrl = libUrl;
        if (this.initPromise) return this.initPromise;

        this.worker = new Worker(new URL('./mxslcWorker.ts', import.meta.url), { type: 'module' });
        this.worker.onmessage = (event: MessageEvent<any>) => {
            const msg = event.data;
            const call = this.pending.get(msg.id);
            if (!call) return;
            this.pending.delete(msg.id);
            if (msg.ok) {
                call.resolve(msg);
            } else {
                call.reject(
                    new SlxCompileError({
                        ...(msg.error || { message: 'Unknown compiler error', errors: [] }),
                        globals: msg.globals,
                        functions: msg.functions,
                    }),
                );
            }
        };
        this.worker.onerror = (event) => {
            const err = new Error(event.message || 'WebAssembly worker crashed.');
            this.rejectAll(err);
            this.resetWorker();
        };

        this.initPromise = this.request<EngineInitInfo>({ op: 'init', libUrl }).then((info) => {
            this.initInfo = info;
            return info;
        });
        this.initPromise.catch(() => {
            this.resetWorker();
        });
        return this.initPromise;
    }

    async compile(
        source: string,
        settings: CompileSettings,
        macros: MacroDefinition[],
        globals: GlobalOverride[],
    ): Promise<CompileResponse> {
        await this.ensureInitialized();
        const res = await this.request<any>({
            op: 'compile',
            source,
            settings,
            macros,
            globals,
        });
        return {
            mtlx: res.mtlx,
            globals: res.globals ?? [],
            functions: res.functions ?? [],
            elapsedMs: res.elapsedMs ?? 0,
        };
    }

    async decompile(mtlx: string): Promise<{ slx: string; elapsedMs: number }> {
        await this.ensureInitialized();
        const res = await this.request<any>({ op: 'decompile', mtlx });
        return { slx: res.slx, elapsedMs: res.elapsedMs ?? 0 };
    }

    /** Hard-aborts any running WASM call (e.g. a huge decompile) by restarting the worker. */
    cancelActiveWork(): void {
        this.rejectAll(new Error('Operation cancelled by user.'));
        this.resetWorker();
    }

    private ensureInitialized(): Promise<EngineInitInfo> {
        if (!this.libUrl) {
            return Promise.reject(new Error('Engine libUrl was not configured.'));
        }
        return this.init(this.libUrl);
    }

    private request<T>(payload: Record<string, unknown>): Promise<T> {
        if (!this.worker) {
            return Promise.reject(new Error('Compiler worker is not available.'));
        }
        const id = this.nextId++;
        return new Promise<T>((resolve, reject) => {
            this.pending.set(id, { resolve, reject });
            this.worker!.postMessage({ id, ...payload });
        });
    }

    private rejectAll(err: Error): void {
        for (const call of this.pending.values()) {
            call.reject(err);
        }
        this.pending.clear();
    }

    private resetWorker(): void {
        if (this.worker) {
            try {
                this.worker.terminate();
            } catch {
                // ignore
            }
        }
        this.worker = null;
        this.initPromise = null;
        this.initInfo = null;
    }
}
