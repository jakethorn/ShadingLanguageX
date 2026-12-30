import * as monaco from 'monaco-editor';
import { findCallContext, type CallContext } from '@slx-lang/callContext';
import { isInCommentOrString, type LexedText } from '@slx-lang/lexer';
import {
    describeInput,
    formatDeclarationHover,
    formatInputHover,
    formatNodeHover,
    functionSignatureHint,
    nodeSignatureHints,
    type SignatureHint,
} from '@slx-lang/signatures';
import { findVisibleVariables, scanSymbols, type ScannedSource, type SlxSymbol } from '@slx-lang/symbols';
import { blankComments, findVersionDirective, type BrowserSlxLanguage, type NodeInput } from './slxLanguage';
import { SLX_LANGUAGE_ID } from './monacoSetup';

const DIRECTIVES = [
    'include', 'library', 'version', 'define', 'undef',
    'ifdef', 'ifndef', 'if', 'elif', 'elifdef', 'elifndef', 'else', 'endif',
];

const PREDEFINED_MACROS = ['__MAIN__', '__INCLUDE__', '__FILE__', '__LINE__'];
const NAME_DIRECTIVES = new Set(['define', 'undef', 'ifdef', 'ifndef', 'elifdef', 'elifndef']);
const CODE_DIRECTIVES = new Set(['define', 'if', 'elif']);
const DEFINE_RE = /^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*)/gm;

const ATTRIBUTES: Record<string, string> = {
    doc: 'Documentation.',
    uiname: 'The name shown in user interfaces.',
    uifolder: 'The folder an input is shown in, such as "Base/Color".',
    uimin: 'The smallest value user interfaces allow.',
    uimax: 'The largest value user interfaces allow.',
    uisoftmin: 'The smallest value of user interface sliders.',
    uisoftmax: 'The largest value of user interface sliders.',
    uistep: 'The step of user interface sliders.',
    uiadvanced: '"true" to show an input only in advanced views.',
    uivisible: '"false" to hide an input in user interfaces.',
    colorspace: 'The colour space of a value or file, such as "srgb_texture".',
    unit: 'The unit of a value, such as "meter".',
    unittype: 'The kind of unit, such as "distance".',
    enum: 'The values an input accepts, separated by commas.',
    enumvalues: 'The values that the enum names stand for, separated by commas.',
    defaultgeomprop: 'The geometric property an input defaults to, such as "Nworld".',
    nodegroup: 'The group of a node definition, such as "math".',
};

const DOCUMENT_ATTRIBUTES: Record<string, string> = {
    colorspace: 'The colour space of the values and files in the document.',
    namespace: 'The namespace of the elements in the document.',
    doc: 'Documentation.',
};

const SORT_ARGUMENT = '0';
const SORT_VARIABLE = '1';
const SORT_DECLARATION = '2';
const SORT_MACRO = '2m';
const SORT_BUILTIN = '3';
const SORT_LANGUAGE = '4';

export interface IntellisenseContext {
    language: BrowserSlxLanguage;
    getVersion: () => string;
    getExternalMacros: () => string[];
}

interface CachedScan {
    versionId: number;
    scanned: ScannedSource;
    definedMacros: string[];
}

const scanCache = new WeakMap<monaco.editor.ITextModel, CachedScan>();

function getScan(model: monaco.editor.ITextModel): CachedScan {
    const versionId = model.getVersionId();
    const existing = scanCache.get(model);
    if (existing && existing.versionId === versionId) return existing;
    const text = model.getValue();
    const scanned = scanSymbols(text);
    const definedMacros = [...blankComments(text).matchAll(DEFINE_RE)].map((m) => m[1]);
    const entry: CachedScan = { versionId, scanned, definedMacros };
    scanCache.set(model, entry);
    return entry;
}

function effectiveVersion(model: monaco.editor.ITextModel, ctx: IntellisenseContext): string {
    return findVersionDirective(model.getValue()) ?? ctx.getVersion();
}

function declarationKind(symbol: SlxSymbol): monaco.languages.CompletionItemKind {
    switch (symbol.kind) {
        case 'class':
            return monaco.languages.CompletionItemKind.Class;
        case 'alias':
            return monaco.languages.CompletionItemKind.Struct;
        case 'function':
        case 'method':
        case 'constructor':
            return monaco.languages.CompletionItemKind.Function;
        default:
            return symbol.modifiers.includes('const')
                ? monaco.languages.CompletionItemKind.Constant
                : monaco.languages.CompletionItemKind.Variable;
    }
}

function appendPlaygroundLink(markdown: string, language: BrowserSlxLanguage, nodeName: string): string {
    const pgUrl = language.playgroundDocLink(nodeName);
    return `${markdown} · [MaterialX Playground Docs](${pgUrl})`;
}

function findMacroRanges(
    lexed: LexedText,
    macros: ReadonlySet<string>,
): Array<{ start: number; end: number }> {
    const ranges: Array<{ start: number; end: number }> = [];
    lexed.tokens.forEach((token, index) => {
        if (token.kind === 'identifier') {
            if (macros.has(token.text) && lexed.tokens[index - 1]?.text !== '.') {
                ranges.push({ start: token.start, end: token.end });
            }
            return;
        }
        if (token.kind !== 'directive') return;
        const directive = /^#[ \t]*([A-Za-z]+)/.exec(token.text);
        if (!directive) return;
        const name = directive[1];
        if (!NAME_DIRECTIVES.has(name) && !CODE_DIRECTIVES.has(name)) return;
        const body = token.text.slice(directive[0].length).replace(/\/\/.*$|\/\*.*$/, '');
        let first = true;
        for (const word of body.matchAll(/"[^"]*"|[A-Za-z_]\w*/g)) {
            if (word[0].startsWith('"')) continue;
            const start = token.start + directive[0].length + word.index!;
            if ((first && NAME_DIRECTIVES.has(name)) || (CODE_DIRECTIVES.has(name) && macros.has(word[0]))) {
                ranges.push({ start, end: start + word[0].length });
            }
            first = false;
        }
    });
    return ranges;
}

export function updateMacroDecorations(
    editor: monaco.editor.IStandaloneCodeEditor,
    previousIds: string[],
    externalMacros: string[],
): string[] {
    const model = editor.getModel();
    if (!model) return previousIds;
    const { scanned, definedMacros } = getScan(model);
    const macroSet = new Set<string>([...PREDEFINED_MACROS, ...definedMacros, ...externalMacros]);
    const uses = findMacroRanges(scanned.lexed, macroSet);
    const decorations: monaco.editor.IModelDeltaDecoration[] = uses.map(({ start, end }) => {
        const s = model.getPositionAt(start);
        const e = model.getPositionAt(end);
        return {
            range: new monaco.Range(s.lineNumber, s.column, e.lineNumber, e.column),
            options: { inlineClassName: 'slx-macro-token' },
        };
    });
    return editor.deltaDecorations(previousIds, decorations);
}

let providersRegistered = false;
let activeCtx: IntellisenseContext | null = null;

export function registerSlxIntellisense(ctx: IntellisenseContext): void {
    activeCtx = ctx;
    if (providersRegistered) return;
    providersRegistered = true;

    // 1. Completion Provider
    monaco.languages.registerCompletionItemProvider(SLX_LANGUAGE_ID, {
        triggerCharacters: ['#', '@', '(', ','],
        provideCompletionItems(model, position) {
            if (!activeCtx) return { suggestions: [] };
            const { language } = activeCtx;
            const lineContent = model.getLineContent(position.lineNumber);
            const linePrefix = lineContent.slice(0, position.column - 1);
            const wordInfo = model.getWordUntilPosition(position);
            const wordRange = new monaco.Range(
                position.lineNumber,
                wordInfo.startColumn,
                position.lineNumber,
                wordInfo.endColumn,
            );

            // #directives
            const directiveMatch = /^\s*#\s*(\w*)$/.exec(linePrefix);
            if (directiveMatch) {
                const startCol = position.column - directiveMatch[1].length;
                const range = new monaco.Range(position.lineNumber, startCol, position.lineNumber, position.column);
                return {
                    suggestions: DIRECTIVES.map((name) => ({
                        label: name,
                        kind: monaco.languages.CompletionItemKind.Keyword,
                        insertText: name === 'define' ? 'define ${1:NAME} ${2:value}' : `${name} `,
                        insertTextRules: monaco.languages.CompletionItemInsertTextRule.InsertAsSnippet,
                        range,
                        detail: 'Preprocessor directive',
                    })),
                };
            }
            if (/^\s*#/.test(linePrefix)) return { suggestions: [] };

            const { scanned, definedMacros } = getScan(model);
            const offset = model.getOffsetAt(position);
            if (isInCommentOrString(scanned.lexed, offset)) return { suggestions: [] };

            // @ / @@ attributes
            const attrMatch = /(@@?)(?:[A-Za-z_][\w-]*\.)?([\w-]*)$/.exec(linePrefix);
            if (attrMatch) {
                const attrs = attrMatch[1] === '@@' ? DOCUMENT_ATTRIBUTES : ATTRIBUTES;
                const startCol = position.column - attrMatch[2].length;
                const range = new monaco.Range(position.lineNumber, startCol, position.lineNumber, position.column);
                return {
                    suggestions: Object.entries(attrs).map(([name, doc]) => ({
                        label: name,
                        kind: monaco.languages.CompletionItemKind.Property,
                        insertText: `${name} "\${1}"`,
                        insertTextRules: monaco.languages.CompletionItemInsertTextRule.InsertAsSnippet,
                        documentation: doc,
                        detail: attrMatch[1] === '@@' ? 'Document attribute' : 'MaterialX attribute',
                        range,
                    })),
                };
            }

            // Skip after '.' (swizzles/fields require type inference)
            if (/\.\s*\w*$/.test(linePrefix)) return { suggestions: [] };

            const version = effectiveVersion(model, activeCtx);
            const suggestions: monaco.languages.CompletionItem[] = [];
            const seen = new Set<string>();
            const add = (item: monaco.languages.CompletionItem) => {
                const key = typeof item.label === 'string' ? item.label : item.label.label;
                if (seen.has(key)) return;
                seen.add(key);
                suggestions.push(item);
            };

            // Named arguments when inside a call
            const call: CallContext | undefined = findCallContext(scanned.lexed, offset);
            if (call?.atArgumentName) {
                const inputs = new Map<string, NodeInput>();
                for (const sig of language.nodeSignatures(call.name, version)) {
                    for (const inp of sig.inputs) {
                        if (!inputs.has(inp.name)) inputs.set(inp.name, inp);
                    }
                }
                const params = new Map<string, string>();
                for (const sym of scanned.symbols) {
                    if ((sym.kind === 'function' || sym.kind === 'constructor') && sym.name === call.name) {
                        for (const p of sym.parameters ?? []) {
                            if (!params.has(p.name)) params.set(p.name, p.label);
                        }
                    }
                }
                let argOrder = 0;
                const pushArg = (name: string, detail: string, doc?: string) => {
                    if (call.usedNames.includes(name)) return;
                    suggestions.push({
                        label: name,
                        kind: monaco.languages.CompletionItemKind.Field,
                        insertText: `${name} = `,
                        detail,
                        documentation: doc ? { value: doc } : undefined,
                        sortText: SORT_ARGUMENT + String(argOrder++).padStart(3, '0'),
                        range: wordRange,
                    });
                };
                for (const [name, label] of params) pushArg(name, label);
                for (const [name, inp] of inputs) {
                    if (!params.has(name)) pushArg(name, `${inp.type} ${name}`, describeInput(inp));
                }
            }

            // Visible variables & parameters
            for (const v of findVisibleVariables(scanned, offset)) {
                add({
                    label: v.name,
                    kind: declarationKind(v),
                    insertText: v.name,
                    detail: v.signature,
                    documentation: v.doc ? { value: v.doc } : undefined,
                    sortText: SORT_VARIABLE + v.name,
                    range: wordRange,
                });
            }

            // Top-level declarations (functions, classes, aliases)
            const byName = new Map<string, SlxSymbol[]>();
            for (const s of scanned.symbols) {
                if (s.kind === 'function' || s.kind === 'class' || s.kind === 'alias') {
                    const list = byName.get(s.name) ?? [];
                    list.push(s);
                    byName.set(s.name, list);
                }
            }
            for (const [name, syms] of byName) {
                const first = syms[0];
                add({
                    label: name,
                    kind: declarationKind(first),
                    insertText: name,
                    detail: syms.length > 1 ? `${first.signature} (+${syms.length - 1} overloads)` : first.signature,
                    documentation: { value: formatDeclarationHover(syms) },
                    sortText: SORT_DECLARATION + name,
                    range: wordRange,
                });
            }

            // Macros (defined in code + active dialog macros + predefined)
            const allMacros = new Set([...definedMacros, ...activeCtx.getExternalMacros(), ...PREDEFINED_MACROS]);
            for (const macroName of allMacros) {
                add({
                    label: macroName,
                    kind: monaco.languages.CompletionItemKind.Constant,
                    insertText: macroName,
                    detail: 'Preprocessor macro',
                    sortText: SORT_MACRO + macroName,
                    range: wordRange,
                });
            }

            // MaterialX nodes for current version
            for (const name of language.nodeNames(version)) {
                const sigs = language.nodeSignatures(name, version);
                const group = sigs.find((s) => s.group)?.group;
                const hoverMd = appendPlaygroundLink(
                    formatNodeHover(name, sigs, version, language.specLink(name)),
                    language,
                    name,
                );
                add({
                    label: name,
                    kind: monaco.languages.CompletionItemKind.Function,
                    insertText: name,
                    detail: group ? `MaterialX node (${group})` : 'MaterialX node',
                    documentation: { value: hoverMd },
                    sortText: SORT_BUILTIN + name,
                    range: wordRange,
                });
            }

            // SLX stdlib functions
            for (const name of language.stdlibFunctionNames()) {
                const overloads = language.stdlibOverloads(name);
                add({
                    label: name,
                    kind: monaco.languages.CompletionItemKind.Function,
                    insertText: name,
                    detail: 'SLX standard library',
                    documentation: { value: formatDeclarationHover(overloads, 'SLX standard library') },
                    sortText: SORT_BUILTIN + name,
                    range: wordRange,
                });
            }

            // Types & keywords
            for (const typeName of language.types) {
                add({
                    label: typeName,
                    kind: monaco.languages.CompletionItemKind.TypeParameter,
                    insertText: typeName,
                    detail: language.data.aliases[typeName]
                        ? `Type alias for ${language.data.aliases[typeName]}`
                        : 'SLX type',
                    sortText: SORT_LANGUAGE + '0' + typeName,
                    range: wordRange,
                });
            }
            for (const kw of language.keywords) {
                add({
                    label: kw,
                    kind: monaco.languages.CompletionItemKind.Keyword,
                    insertText: kw,
                    detail: 'SLX keyword',
                    sortText: SORT_LANGUAGE + '1' + kw,
                    range: wordRange,
                });
            }

            return { suggestions };
        },
    });

    // 2. Hover Provider
    monaco.languages.registerHoverProvider(SLX_LANGUAGE_ID, {
        provideHover(model, position) {
            if (!activeCtx) return null;
            const { language } = activeCtx;
            const word = model.getWordAtPosition(position);
            if (!word) return null;

            const { scanned } = getScan(model);
            const startOffset = model.getOffsetAt({ lineNumber: position.lineNumber, column: word.startColumn });
            if (isInCommentOrString(scanned.lexed, startOffset)) return null;

            const version = effectiveVersion(model, activeCtx);
            const range = new monaco.Range(
                position.lineNumber,
                word.startColumn,
                position.lineNumber,
                word.endColumn,
            );
            const name = word.word;

            // Check if hovering a named argument (`name = ...`) inside a call
            const lineAfter = model.getLineContent(position.lineNumber).slice(word.endColumn - 1);
            if (/^\s*=(?!=)/.test(lineAfter)) {
                const call = findCallContext(scanned.lexed, startOffset);
                if (call) {
                    for (const sym of scanned.symbols) {
                        if ((sym.kind === 'function' || sym.kind === 'constructor') && sym.name === call.name) {
                            const param = sym.parameters?.find((p) => p.name === name);
                            if (param) {
                                return {
                                    range,
                                    contents: [{ value: ['```slx', param.label, '```', param.doc ?? ''].join('\n') }],
                                };
                            }
                        }
                    }
                    for (const sig of language.nodeSignatures(call.name, version)) {
                        const input = sig.inputs.find((i) => i.name === name);
                        if (input) {
                            return { range, contents: [{ value: formatInputHover(call.name, input) }] };
                        }
                    }
                }
            }

            // Visible variable / parameter
            const declared = scanned.all.find(
                (s) => s.nameStart === startOffset && s.kind !== 'function' && s.kind !== 'method',
            );
            const variable = declared ?? findVisibleVariables(scanned, startOffset).find((s) => s.name === name);
            if (variable) {
                return { range, contents: [{ value: formatDeclarationHover([variable]) }] };
            }

            // User function / class / alias
            const userDecls = scanned.symbols.filter(
                (s) => (s.kind === 'function' || s.kind === 'class' || s.kind === 'alias') && s.name === name,
            );
            if (userDecls.length > 0) {
                return { range, contents: [{ value: formatDeclarationHover(userDecls) }] };
            }

            // MaterialX node + SLX stdlib
            const parts: string[] = [];
            const sigs = language.nodeSignatures(name, version);
            if (sigs.length > 0) {
                parts.push(
                    appendPlaygroundLink(formatNodeHover(name, sigs, version, language.specLink(name)), language, name),
                );
            }
            const stdlib = language.stdlibOverloads(name);
            if (stdlib.length > 0) {
                parts.push(
                    formatDeclarationHover(
                        stdlib,
                        parts.length > 0 ? 'Also defined in the SLX standard library' : 'SLX standard library',
                    ),
                );
            }
            if (parts.length > 0) {
                return { range, contents: [{ value: parts.join('\n\n---\n\n') }] };
            }

            // Type alias
            const canonical = language.data.aliases[name];
            if (canonical) {
                return { range, contents: [{ value: `\`\`\`slx\nusing ${name} = ${canonical};\n\`\`\`` }] };
            }

            return null;
        },
    });

    // 3. Signature Help Provider
    monaco.languages.registerSignatureHelpProvider(SLX_LANGUAGE_ID, {
        signatureHelpTriggerCharacters: ['(', ','],
        signatureHelpRetriggerCharacters: [','],
        provideSignatureHelp(model, position, _token, context) {
            if (!activeCtx) return null;
            const { language } = activeCtx;
            const { scanned } = getScan(model);
            const offset = model.getOffsetAt(position);
            if (isInCommentOrString(scanned.lexed, offset)) return null;

            const call = findCallContext(scanned.lexed, offset);
            if (!call) return null;

            const version = effectiveVersion(model, activeCtx);
            const declared = scanned.symbols.filter(
                (s) => (s.kind === 'function' || s.kind === 'constructor') && s.name === call.name,
            );
            let hints: SignatureHint[] = declared.map(functionSignatureHint);
            if (hints.length === 0) {
                let sigs = language.nodeSignatures(call.name, version);
                if (call.templateArguments.length === 1) {
                    const canonical = language.canonicalType(call.templateArguments[0]);
                    const matching = sigs.filter((s) => s.outputs.length === 1 && s.outputs[0].type === canonical);
                    if (matching.length > 0) sigs = matching;
                }
                hints = [
                    ...nodeSignatureHints(call.name, sigs, language.specLink(call.name)),
                    ...language.stdlibOverloads(call.name).map(functionSignatureHint),
                ];
            }
            if (hints.length === 0) return null;

            const fits = (hint: SignatureHint) =>
                call.namedArgument !== undefined
                    ? hint.parameters.some((p) => p.name === call.namedArgument)
                    : hint.parameters.length > call.argumentIndex;
            const prev = context.activeSignatureHelp?.activeSignature;
            const activeSignature =
                prev !== undefined && prev < hints.length && fits(hints[prev])
                    ? prev
                    : Math.max(0, hints.findIndex(fits));
            const active = hints[activeSignature];
            const activeParameter =
                call.namedArgument !== undefined
                    ? Math.max(0, active.parameters.findIndex((p) => p.name === call.namedArgument))
                    : call.argumentIndex;

            return {
                value: {
                    signatures: hints.map((h) => ({
                        label: h.label,
                        documentation: h.documentation ? { value: h.documentation } : undefined,
                        parameters: h.parameters.map((p) => ({
                            label: p.range,
                            documentation: p.documentation ? { value: p.documentation } : undefined,
                        })),
                    })),
                    activeSignature,
                    activeParameter,
                },
                dispose() {},
            };
        },
    });
}
