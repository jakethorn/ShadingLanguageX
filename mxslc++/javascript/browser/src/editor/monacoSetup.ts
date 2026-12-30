import * as monaco from 'monaco-editor';
import editorWorker from 'monaco-editor/esm/vs/editor/editor.worker?worker';
import { shikiToMonaco } from '@shikijs/monaco';
import { createHighlighterCore } from 'shiki/core';
import { createOnigurumaEngine } from 'shiki/engine/oniguruma';
import type { LanguageRegistration, ThemeRegistration } from 'shiki/core';
import langXml from 'shiki/langs/xml.mjs';
import themeDarkPlus from 'shiki/themes/dark-plus.mjs';
import themeLightPlus from 'shiki/themes/light-plus.mjs';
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

export interface TextMateRule {
    name?: string;
    scope: string | string[];
    settings: { foreground?: string; fontStyle?: string };
}

export interface SyntaxDataFile {
    grammar: Record<string, unknown>;
    tokenColors: {
        dark: TextMateRule[];
        light: TextMateRule[];
    };
    colors: {
        dark: Record<string, string>;
        light: Record<string, string>;
    };
}

let registered = false;

export async function registerSlxMonaco(syntax: SyntaxDataFile): Promise<void> {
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

    // Layer the exact VS Code extension SLX TextMate rules (generated from
    // tools/vscode_extension/gen_extension.py) on top of VS Code's Dark+ / Light+
    // themes so both SLX and MaterialX XML match VS Code byte-for-byte.
    const slxDarkTheme: ThemeRegistration = {
        ...themeDarkPlus,
        name: SLX_DARK_THEME,
        type: 'dark',
        colors: {
            ...(themeDarkPlus.colors || {}),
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
            'editorBracketHighlight.foreground1': '#d4d8e0',
            'editorBracketHighlight.foreground2': '#d4d8e0',
            'editorBracketHighlight.foreground3': '#d4d8e0',
            'editorBracketHighlight.foreground4': '#d4d8e0',
            'editorBracketHighlight.foreground5': '#d4d8e0',
            'editorBracketHighlight.foreground6': '#d4d8e0',
        },
        tokenColors: [...(themeDarkPlus.tokenColors || []), ...syntax.tokenColors.dark],
    };

    const slxLightTheme: ThemeRegistration = {
        ...themeLightPlus,
        name: SLX_LIGHT_THEME,
        type: 'light',
        colors: {
            ...(themeLightPlus.colors || {}),
            'editor.background': '#ffffff',
            'editor.foreground': '#24292f',
            'editorLineNumber.foreground': '#8c959f',
            'editorLineNumber.activeForeground': '#24292f',
            'editor.lineHighlightBackground': '#f6f8fa',
            'editorGutter.background': '#ffffff',
            'editorBracketHighlight.foreground1': '#24292f',
            'editorBracketHighlight.foreground2': '#24292f',
            'editorBracketHighlight.foreground3': '#24292f',
            'editorBracketHighlight.foreground4': '#24292f',
            'editorBracketHighlight.foreground5': '#24292f',
            'editorBracketHighlight.foreground6': '#24292f',
        },
        tokenColors: [...(themeLightPlus.tokenColors || []), ...syntax.tokenColors.light],
    };

    const slxGrammar: LanguageRegistration = {
        ...(syntax.grammar as unknown as LanguageRegistration),
        name: SLX_LANGUAGE_ID,
    };

    const highlighter = await createHighlighterCore({
        themes: [slxDarkTheme, slxLightTheme],
        langs: [slxGrammar, langXml],
        engine: createOnigurumaEngine(() => import('shiki/wasm')),
    });

    shikiToMonaco(highlighter, monaco);
}

export function monacoThemeFor(mode: ThemeMode): string {
    return mode === 'dark' ? SLX_DARK_THEME : SLX_LIGHT_THEME;
}
