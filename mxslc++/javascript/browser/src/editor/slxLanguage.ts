import type { LanguageDataFile, NodeSignature } from '@slx-lang/languageData';
import { scanSymbols, type ScannedSource, type SlxSymbol } from '@slx-lang/symbols';

export type { LanguageDataFile, NodeInput, NodeOutput, NodeSignature } from '@slx-lang/languageData';

function compareVersions(a: string, b: string): number {
    const pa = a.split('.').map(Number);
    const pb = b.split('.').map(Number);
    for (let i = 0; i < Math.max(pa.length, pb.length); i++) {
        const diff = (pa[i] ?? 0) - (pb[i] ?? 0);
        if (diff !== 0) return diff;
    }
    return 0;
}

export function blankComments(text: string): string {
    return text.replace(/\/\/[^\n]*|\/\*[\s\S]*?(?:\*\/|$)/g, (match) => match.replace(/[^\n]/g, ' '));
}

export function findVersionDirective(text: string): string | undefined {
    return /^[ \t]*#[ \t]*version[ \t]+([0-9][0-9.]*)/m.exec(blankComments(text))?.[1];
}

export class BrowserSlxLanguage {
    readonly keywords: Set<string>;
    readonly types: Set<string>;
    readonly builtinFunctions: Set<string>;
    private readonly stdlibFunctions = new Map<string, SlxSymbol[]>();

    constructor(
        readonly data: LanguageDataFile,
        readonly stdlib: ScannedSource,
    ) {
        this.keywords = new Set(data.keywords.all);
        this.types = new Set(data.types);
        this.builtinFunctions = new Set(data.builtinFunctions);
        for (const symbol of stdlib.symbols) {
            if (symbol.kind !== 'function' || symbol.name.startsWith('__')) continue;
            const list = this.stdlibFunctions.get(symbol.name) ?? [];
            list.push(symbol);
            this.stdlibFunctions.set(symbol.name, list);
        }
    }

    static async load(dataBaseUrl: string): Promise<BrowserSlxLanguage> {
        const [dataRes, stdlibRes] = await Promise.all([
            fetch(new URL('language-data.json', dataBaseUrl).href),
            fetch(new URL('stdlib.mxsl', dataBaseUrl).href),
        ]);
        if (!dataRes.ok) {
            throw new Error(`Failed to load language-data.json (${dataRes.status})`);
        }
        const data = (await dataRes.json()) as LanguageDataFile;
        const stdlibText = stdlibRes.ok ? await stdlibRes.text() : '';
        return new BrowserSlxLanguage(data, scanSymbols(stdlibText));
    }

    get versions(): string[] {
        return this.data.versions;
    }

    resolveVersion(version: string): string {
        if (this.versions.includes(version)) return version;
        const older = this.versions.filter((v) => compareVersions(v, version) < 0);
        return older.length > 0 ? older[older.length - 1] : this.versions[0];
    }

    canonicalType(type: string): string {
        return this.data.aliases[type] ?? type;
    }

    nodeNames(version: string): string[] {
        const resolved = this.resolveVersion(version);
        return Object.keys(this.data.nodes).filter((name) =>
            this.data.nodes[name].some((s) => s.versions.includes(resolved)),
        );
    }

    nodeSignatures(name: string, version: string): NodeSignature[] {
        const resolved = this.resolveVersion(version);
        return (this.data.nodes[name] ?? []).filter((s) => s.versions.includes(resolved));
    }

    specLink(name: string): string | undefined {
        return this.data.specLinks?.[name];
    }

    playgroundDocLink(name: string): string {
        return `https://joaovbs96.github.io/MaterialXPlayground/docs.html#/${encodeURIComponent(name)}`;
    }

    stdlibFunctionNames(): string[] {
        return [...this.stdlibFunctions.keys()];
    }

    stdlibOverloads(name: string): SlxSymbol[] {
        return this.stdlibFunctions.get(name) ?? [];
    }

    nodeGroups(version: string): string[] {
        const resolved = this.resolveVersion(version);
        const groups = new Set<string>();
        for (const sigs of Object.values(this.data.nodes)) {
            for (const sig of sigs) {
                if (sig.versions.includes(resolved) && sig.group) {
                    groups.add(sig.group);
                }
            }
        }
        return [...groups].sort();
    }
}
