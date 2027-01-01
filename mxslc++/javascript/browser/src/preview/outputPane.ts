import * as monaco from 'monaco-editor';
import { monacoThemeFor } from '../editor/monacoSetup';
import type { OutputMode, ThemeMode } from '../types';

interface MaterialXViewerElement extends HTMLElement {
    version: string;
    theme: string;
    geometry: string;
    controls: string;
    ready: boolean;
    load(
        xml: string,
        opts?: { textures?: Record<string, Blob>; name?: string },
    ): Promise<Array<{ name: string; type: string }>>;
    resetCamera(): void;
}

const VIEWER_SUPPORTED_VERSIONS = new Set(['1.39.6', '1.39.5', '1.39.4']);

const VIEWER_THEME_COLORS: Record<ThemeMode, { accent: string; surface: string; text: string; radius: string }> = {
    dark: { accent: '#4c8dff', surface: '#1e2430', text: '#e2e8f0', radius: '6px' },
    light: { accent: '#2563eb', surface: '#f8fafc', text: '#1e293b', radius: '6px' },
};

export function viewerVersionFor(slxVersion: string): { version: string; fallback: boolean } {
    if (VIEWER_SUPPORTED_VERSIONS.has(slxVersion)) {
        return { version: slxVersion, fallback: false };
    }
    return { version: '1.39.4', fallback: true };
}

export interface OutputPaneCallbacks {
    onViewerError: (message: string) => void;
    onViewerReady: (version: string | null) => void;
    onModeChange: (mode: OutputMode) => void;
}

export class OutputPane {
    private xmlEditor: monaco.editor.IStandaloneCodeEditor;
    private viewerEl: MaterialXViewerElement | null = null;
    private mode: OutputMode = 'preview';
    private lastLoadedXml = '';
    private lastLoadedTextureRevision = -1;
    private loadCounter = 0;

    private previewWrap: HTMLElement;
    private xmlWrap: HTMLElement;
    private staleBanner: HTMLElement;
    private versionBanner: HTMLElement;
    private modeButtons: Record<OutputMode, HTMLButtonElement>;

    constructor(
        private readonly rootEl: HTMLElement,
        initialTheme: ThemeMode,
        initialMode: OutputMode,
        private readonly callbacks: OutputPaneCallbacks,
    ) {
        this.previewWrap = rootEl.querySelector('#preview-pane')!;
        this.xmlWrap = rootEl.querySelector('#xml-pane')!;
        this.staleBanner = rootEl.querySelector('#preview-stale-banner')!;
        this.versionBanner = rootEl.querySelector('#preview-version-banner')!;
        this.modeButtons = {
            preview: rootEl.querySelector('#btn-mode-preview')!,
            xml: rootEl.querySelector('#btn-mode-xml')!,
        };

        this.xmlEditor = monaco.editor.create(rootEl.querySelector('#xml-editor-host')!, {
            value: '',
            language: 'xml',
            theme: monacoThemeFor(initialTheme),
            automaticLayout: true,
            minimap: { enabled: false },
            fontSize: 12.5,
            lineHeight: 19,
            scrollBeyondLastLine: false,
            wordWrap: 'on',
            renderLineHighlight: 'line',
            bracketPairColorization: { enabled: false },
            guides: { bracketPairs: false },
            tabSize: 4,
            insertSpaces: true,
            detectIndentation: false,
        });

        this.xmlEditor.getModel()?.updateOptions({
            tabSize: 4,
            indentSize: 4,
            insertSpaces: true,
            bracketColorizationOptions: {
                enabled: false,
                independentColorPoolPerBracketType: false,
            },
        });

        this.viewerEl = rootEl.querySelector('materialx-viewer') as MaterialXViewerElement | null;
        if (this.viewerEl) {
            this.applyViewerTheme(initialTheme);
            this.viewerEl.addEventListener('mtlx-ready', (e: Event) => {
                const detail = (e as CustomEvent<{ version?: string | null }>).detail;
                this.callbacks.onViewerReady(detail?.version ?? null);
            });
            this.viewerEl.addEventListener('mtlx-error', (e: Event) => {
                const detail = (e as CustomEvent<{ message?: string }>).detail;
                const message = detail?.message || 'Unknown 3D viewer error.';
                this.callbacks.onViewerError(message);
            });
        }

        (['preview', 'xml'] as OutputMode[]).forEach((m) => {
            this.modeButtons[m].addEventListener('click', () => this.setMode(m));
        });

        this.setMode(initialMode, false);
    }

    setMode(mode: OutputMode, notify = true): void {
        this.mode = mode;
        this.rootEl.dataset.outputMode = mode;
        this.previewWrap.classList.toggle('hidden', mode === 'xml');
        this.xmlWrap.classList.toggle('hidden', mode === 'preview');
        (['preview', 'xml'] as OutputMode[]).forEach((m) => {
            this.modeButtons[m].classList.toggle('active', m === mode);
        });
        requestAnimationFrame(() => this.xmlEditor.layout());
        if (notify) this.callbacks.onModeChange(mode);
    }

    getMode(): OutputMode {
        return this.mode;
    }

    setTheme(theme: ThemeMode): void {
        monaco.editor.setTheme(monacoThemeFor(theme));
        this.applyViewerTheme(theme);
    }

    private applyViewerTheme(theme: ThemeMode): void {
        if (!this.viewerEl) return;
        const palette = VIEWER_THEME_COLORS[theme];
        this.viewerEl.setAttribute('theme', theme);
        this.viewerEl.setAttribute('accent', palette.accent);
        this.viewerEl.setAttribute('surface', palette.surface);
        this.viewerEl.setAttribute('text', palette.text);
        this.viewerEl.setAttribute('radius', palette.radius);
    }

    setMaterialXVersion(slxVersion: string): void {
        const { version, fallback } = viewerVersionFor(slxVersion);
        if (this.viewerEl && this.viewerEl.getAttribute('version') !== version) {
            this.viewerEl.setAttribute('version', version);
            // Changing version reloads the viewer iframe, so force the next compile to push XML again.
            this.lastLoadedXml = '';
            this.lastLoadedTextureRevision = -1;
        }
        if (fallback) {
            this.versionBanner.textContent = `3D viewer renders with MaterialX ${version} (compiled target is ${slxVersion}).`;
            this.versionBanner.classList.remove('hidden');
        } else {
            this.versionBanner.classList.add('hidden');
        }
    }

    setStale(isStale: boolean): void {
        this.staleBanner.classList.toggle('hidden', !isStale || !this.lastLoadedXml);
    }

    getXml(): string {
        return this.xmlEditor.getValue();
    }

    setXml(xml: string): void {
        if (this.xmlEditor.getValue() !== xml) {
            this.xmlEditor.setValue(xml);
        }
    }

    async updateCompiledOutput(
        mtlx: string,
        textures: Record<string, Blob>,
        textureRevision: number,
        forceReload = false,
    ): Promise<boolean> {
        this.setXml(mtlx);
        this.setStale(false);

        if (
            !forceReload &&
            mtlx === this.lastLoadedXml &&
            textureRevision === this.lastLoadedTextureRevision
        ) {
            return false;
        }

        if (!this.viewerEl || typeof this.viewerEl.load !== 'function') {
            this.lastLoadedXml = mtlx;
            this.lastLoadedTextureRevision = textureRevision;
            return false;
        }

        const token = ++this.loadCounter;
        try {
            await this.viewerEl.load(mtlx, {
                textures,
                name: 'SLX Shader',
            });
            if (token !== this.loadCounter) return false;
            this.lastLoadedXml = mtlx;
            this.lastLoadedTextureRevision = textureRevision;
            return true;
        } catch (err) {
            if (token !== this.loadCounter) return false;
            const message = err instanceof Error ? err.message : String(err);
            if (!/no renderable/i.test(message)) {
                this.callbacks.onViewerError(message);
            }
            return false;
        }
    }

    layout(): void {
        this.xmlEditor.layout();
    }
}
