import * as monaco from 'monaco-editor';
import editorWorker from 'monaco-editor/esm/vs/editor/editor.worker?worker';
import type { BrowserSlxLanguage } from './slxLanguage';
import type { ThemeMode } from '../types';

// Configure Monaco's bundled core web worker (no CDN, works with Vite base: './').
(self as unknown as { MonacoEnvironment?: monaco.Environment }).MonacoEnvironment = {
    getWorker() {
        return new editorWorker();
    },
};

export const SLX_LANGUAGE_ID = 'slx';
export const SLX_DARK_THEME = 'slx-dark';
export const SLX_LIGHT_THEME = 'slx-light';

// Colors matching MaterialX Playground and tools/vscode_extension/gen_extension.py (PLAYGROUND_COLORS).
export const PLAYGROUND_COLORS = {
    dark: {
        comment: '6a9955',
        string: 'ce9178',
        number: 'b5cea8',
        keyword: '569cd6',
        type: '4ec9b0',
        directive: 'c586c0',
        attribute: 'dcdcaa',
        argument: 'e49a9a',
        builtin: 'cabe91',
        macro: 'c3a6e0',
        plain: 'cccccc',
    },
    light: {
        comment: '008000',
        string: 'a31515',
        number: '08794f',
        keyword: '0000ff',
        type: '217a93',
        directive: 'af00db',
        attribute: '795e26',
        argument: 'ba3b5b',
        builtin: '7e6f44',
        macro: '7b3f9e',
        plain: '24292f',
    },
} as const;

let registered = false;

export function registerSlxMonaco(language: BrowserSlxLanguage): void {
    if (registered) return;
    registered = true;

    monaco.languages.register({
        id: SLX_LANGUAGE_ID,
        aliases: ['ShadingLanguageX', 'SLX', 'MXSL'],
        extensions: ['.mxsl', '.slx'],
    });

    monaco.languages.setLanguageConfiguration(SLX_LANGUAGE_ID, {
        comments: {
            lineComment: '//',
            blockComment: ['/*', '*/'],
        },
        brackets: [
            ['{', '}'],
            ['[', ']'],
            ['(', ')'],
        ],
        autoClosingPairs: [
            { open: '{', close: '}' },
            { open: '[', close: ']' },
            { open: '(', close: ')' },
            { open: '"', close: '"', notIn: ['string'] },
        ],
        surroundingPairs: [
            { open: '{', close: '}' },
            { open: '[', close: ']' },
            { open: '(', close: ')' },
            { open: '"', close: '"' },
        ],
        folding: {
            markers: {
                start: /^\s*#\s*(if|ifdef|ifndef)\b/,
                end: /^\s*#\s*endif\b/,
            },
        },
    });

    const keywords = [...language.keywords];
    const types = [...language.types];
    const builtins = [...language.builtinFunctions];

    monaco.languages.setMonarchTokensProvider(SLX_LANGUAGE_ID, {
        keywords,
        types,
        builtins,
        predefinedMacros: ['__MAIN__', '__INCLUDE__', '__FILE__', '__LINE__'],
        tokenizer: {
            root: [
                // Preprocessor directives
                [/^\s*#\s*[a-zA-Z_]\w*/, 'directive'],

                // Comments
                [/\/\/.*$/, 'comment'],
                [/\/\*/, 'comment', '@comment'],

                // Strings
                [/"([^"\\]|\\.)*$/, 'string.invalid'],
                [/"/, 'string', '@string'],

                // MaterialX attributes (@doc, @in.uiname, @@colorspace)
                [/@@?[a-zA-Z_][\w-]*(?:\.[\w-]+)?/, 'attribute'],

                // Named arguments (`base_color =` but not `==`)
                [/([a-zA-Z_]\w*)(\s*)(=(?!=))/, ['argument', 'white', 'operator']],

                // Built-in function call (`name(` or `name<...>(`)
                [
                    /[a-zA-Z_]\w*(?=\s*(?:<[^;{}()]*>)?\s*\()/,
                    {
                        cases: {
                            '@keywords': 'keyword',
                            '@types': 'type',
                            '@builtins': 'builtin',
                            '@default': 'identifier',
                        },
                    },
                ],

                // Identifiers, keywords, types, predefined macros
                [
                    /[a-zA-Z_]\w*/,
                    {
                        cases: {
                            '@predefinedMacros': 'macro',
                            '@keywords': 'keyword',
                            '@types': 'type',
                            '@default': 'identifier',
                        },
                    },
                ],

                // Numbers
                [/(?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?[fF]?/, 'number.float'],
                [/\d+(?:[eE][+-]?\d+)?[fF]?/, 'number'],

                // Delimiters & operators
                [/[{}()\[\]]/, '@brackets'],
                [/[+\-*/%=<>!&|^~?:;,.]/, 'operator'],
                [/\s+/, 'white'],
            ],
            comment: [
                [/[^/*]+/, 'comment'],
                [/\*\//, 'comment', '@pop'],
                [/[/*]/, 'comment'],
            ],
            string: [
                [/[^\\"]+/, 'string'],
                [/\\./, 'string.escape'],
                [/"/, 'string', '@pop'],
            ],
        },
    });

    monaco.editor.defineTheme(SLX_DARK_THEME, {
        base: 'vs-dark',
        inherit: true,
        rules: [
            { token: 'comment', foreground: PLAYGROUND_COLORS.dark.comment },
            { token: 'string', foreground: PLAYGROUND_COLORS.dark.string },
            { token: 'string.escape', foreground: PLAYGROUND_COLORS.dark.string },
            { token: 'number', foreground: PLAYGROUND_COLORS.dark.number },
            { token: 'number.float', foreground: PLAYGROUND_COLORS.dark.number },
            { token: 'keyword', foreground: PLAYGROUND_COLORS.dark.keyword },
            { token: 'type', foreground: PLAYGROUND_COLORS.dark.type },
            { token: 'directive', foreground: PLAYGROUND_COLORS.dark.directive },
            { token: 'attribute', foreground: PLAYGROUND_COLORS.dark.attribute },
            { token: 'argument', foreground: PLAYGROUND_COLORS.dark.argument },
            { token: 'builtin', foreground: PLAYGROUND_COLORS.dark.builtin },
            { token: 'macro', foreground: PLAYGROUND_COLORS.dark.macro },
            { token: 'identifier', foreground: PLAYGROUND_COLORS.dark.plain },
            { token: 'operator', foreground: PLAYGROUND_COLORS.dark.plain },
        ],
        colors: {
            'editor.background': '#13161d',
            'editor.foreground': '#d4d8e0',
            'editorLineNumber.foreground': '#525b6d',
            'editorLineNumber.activeForeground': '#aeb7c7',
            'editor.lineHighlightBackground': '#1c212c',
            'editorGutter.background': '#13161d',
            'editorWidget.background': '#1a1e28',
            'editorWidget.border': '#2e3646',
            'editorSuggestWidget.background': '#1a1e28',
            'editorSuggestWidget.border': '#2e3646',
            'editorSuggestWidget.selectedBackground': '#26344d',
            'editorHoverWidget.background': '#1a1e28',
            'editorHoverWidget.border': '#2e3646',
        },
    });

    monaco.editor.defineTheme(SLX_LIGHT_THEME, {
        base: 'vs',
        inherit: true,
        rules: [
            { token: 'comment', foreground: PLAYGROUND_COLORS.light.comment },
            { token: 'string', foreground: PLAYGROUND_COLORS.light.string },
            { token: 'string.escape', foreground: PLAYGROUND_COLORS.light.string },
            { token: 'number', foreground: PLAYGROUND_COLORS.light.number },
            { token: 'number.float', foreground: PLAYGROUND_COLORS.light.number },
            { token: 'keyword', foreground: PLAYGROUND_COLORS.light.keyword },
            { token: 'type', foreground: PLAYGROUND_COLORS.light.type },
            { token: 'directive', foreground: PLAYGROUND_COLORS.light.directive },
            { token: 'attribute', foreground: PLAYGROUND_COLORS.light.attribute },
            { token: 'argument', foreground: PLAYGROUND_COLORS.light.argument },
            { token: 'builtin', foreground: PLAYGROUND_COLORS.light.builtin },
            { token: 'macro', foreground: PLAYGROUND_COLORS.light.macro },
            { token: 'identifier', foreground: PLAYGROUND_COLORS.light.plain },
            { token: 'operator', foreground: PLAYGROUND_COLORS.light.plain },
        ],
        colors: {
            'editor.background': '#ffffff',
            'editor.foreground': '#1f2328',
            'editorLineNumber.foreground': '#8c959f',
            'editorLineNumber.activeForeground': '#24292f',
            'editor.lineHighlightBackground': '#f6f8fa',
            'editorGutter.background': '#ffffff',
        },
    });
}

export function monacoThemeFor(mode: ThemeMode): string {
    return mode === 'dark' ? SLX_DARK_THEME : SLX_LIGHT_THEME;
}
