import * as monaco from 'monaco-editor';
import { monacoThemeFor } from '../editor/monacoSetup';
import type { OutputMode, ThemeMode } from '../types';

interface MaterialXViewerElement extends HTMLElement {
    version: string;
    theme: string;
    geometry: string;
    controls: string;
    ready: boolean;
    load(xml: string, opts?: { textures?: Record<string, Blob>; name?: string }): Promise<Array<{ name: string; type: string }>>;
    resetCamera(): void;
}

const VIEWER_SUPPORTED_VERSIONS = new Set(['1.39.6', '1.39.5', '1.39.4']);

export function viewerVersionFor(slxVersion: string): { version: string; fallback: boolean } {
    if (VIEWER_SUPPORTED_VERSIONS.has(slxVersion)) {
        return { version: slxVersion, fallback: false };
    }
    return { version: '1.39.4', fallback: true };
}

export interface OutputPaneCallbacks {
    onDecompileRequested: (mtlx: string) => void;
    onCancelDecompile: () => void;
    onLoadMtlxFile: () => void;
    onExportMtlx: () => void;
    onViewerError: (message: string) => void;
    onViewerReady: (version: string | null) => void;
    onModeChange: (mode: OutputMode) => void;
    onLog: (level: 'info' | 'success' | 'warning' | 'error', message: string) => void;
}

export class OutputPane {
    private xmlEditor: monaco.editor.IStandaloneCodeEditor;
    private viewerEl: MaterialXViewerElement | null = null;
    private mode: OutputMode = 'preview';
    private lastLoadedXml = '';
    private loadCounter = 0;

    private previewWrap: HTMLElement;
    private xmlWrap: HTMLElement;
    private staleBanner: HTMLElement;
    private noRenderableBanner: HTMLElement;
    private versionBanner: HTMLElement;
    private renderableBadge: HTMLElement;
    private decompileBtn: HTMLButtonElement;
    private cancelDecompileBtn: HTMLButtonElement;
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
        this.noRenderableBanner = rootEl.querySelector('#preview-no-renderable-banner')!;
        this.versionBanner = rootEl.querySelector('#preview-version-banner')!;
        this.renderableBadge = rootEl.querySelector('#renderable-count-badge')!;
        this.decompileBtn = rootEl.querySelector('#btn-decompile')!;
        this.cancelDecompileBtn = rootEl.querySelector('#btn-cancel-decompile')!;
        this.modeButtons = {
            preview: rootEl.querySelector('#btn-mode-preview')!,
            xml: rootEl.querySelector('#btn-mode-xml')!,
            split: rootEl.querySelector('#btn-mode-split')!,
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
            tabSize: 2,
        });

        this.xmlEditor.getModel()?.updateOptions({
            bracketColorizationOptions: {
                enabled: false,
                independentColorPoolPerBracketType: false,
            },
        });

        this.viewerEl = rootEl.querySelector('materialx-viewer') as MaterialXViewerElement | null;
        if (this.viewerEl) {
            this.viewerEl.setAttribute('theme', initialTheme);
            this.viewerEl.addEventListener('mtlx-ready', (e: Event) => {
                const detail = (e as CustomEvent<{ version?: string | null }>).detail;
                this.callbacks.onViewerReady(detail?.version ?? null);
            });
            this.viewerEl.addEventListener('mtlx-renderables', (e: Event) => {
                const list = (e as CustomEvent<Array<{ name: string; type: string }>>).detail || [];
                this.updateRenderablesUi(list);
            });
            this.viewerEl.addEventListener('mtlx-error', (e: Event) => {
                const detail = (e as CustomEvent<{ message?: string }>).detail;
                const message = detail?.message || 'Unknown 3D viewer error.';
                this.callbacks.onViewerError(message);
            });
        }

        // Mode toggles
        (['preview', 'xml', 'split'] as OutputMode[]).forEach((m) => {
            this.modeButtons[m].addEventListener('click', () => this.setMode(m));
        });

        // XML toolbar buttons
        this.decompileBtn.addEventListener('click', () => {
            this.callbacks.onDecompileRequested(this.xmlEditor.getValue());
        });
        this.cancelDecompileBtn.addEventListener('click', () => {
            this.callbacks.onCancelDecompile();
        });
        rootEl.querySelector('#btn-load-mtlx')?.addEventListener('click', () => {
            this.callbacks.onLoadMtlxFile();
        });
        rootEl.querySelector('#btn-copy-xml')?.addEventListener('click', (e) => {
            const btn = e.currentTarget as HTMLButtonElement;
            navigator.clipboard?.writeText(this.xmlEditor.getValue()).catch(() => {});
            const prev = btn.textContent;
            btn.textContent = 'Copied';
            setTimeout(() => {
                btn.textContent = prev;
            }, 1200);
        });
        rootEl.querySelector('#btn-download-xml')?.addEventListener('click', () => {
            this.callbacks.onExportMtlx();
        });
        rootEl.querySelector('#btn-switch-to-xml')?.addEventListener('click', () => {
            this.setMode('xml');
        });

        this.setMode(initialMode, false);
    }

    setMode(mode: OutputMode, notify = true): void {
        this.mode = mode;
        this.rootEl.dataset.outputMode = mode;
        this.previewWrap.classList.toggle('hidden', mode === 'xml');
        this.xmlWrap.classList.toggle('hidden', mode === 'preview');
        (['preview', 'xml', 'split'] as OutputMode[]).forEach((m) => {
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
        if (this.viewerEl) {
            this.viewerEl.setAttribute('theme', theme);
        }
    }

    setMaterialXVersion(slxVersion: string): void {
        const { version, fallback } = viewerVersionFor(slxVersion);
        if (this.viewerEl && this.viewerEl.getAttribute('version') !== version) {
            this.viewerEl.setAttribute('version', version);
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

    setDecompiling(active: boolean): void {
        this.decompileBtn.disabled = active;
        this.decompileBtn.textContent = active ? 'Decompiling...' : 'Decompile → SLX';
        this.cancelDecompileBtn.classList.toggle('hidden', !active);
    }

    getXml(): string {
        return this.xmlEditor.getValue();
    }

    setXml(xml: string): void {
        if (this.xmlEditor.getValue() !== xml) {
            this.xmlEditor.setValue(xml);
        }
    }

    async updateCompiledOutput(mtlx: string, textures: Record<string, Blob>): Promise<void> {
        this.setXml(mtlx);
        this.setStale(false);
        this.lastLoadedXml = mtlx;

        if (!this.viewerEl || typeof this.viewerEl.load !== 'function') {
            return;
        }

        const token = ++this.loadCounter;
        try {
            const renderables = await this.viewerEl.load(mtlx, {
                textures,
                name: 'SLX Shader',
            });
            if (token !== this.loadCounter) return;
            this.updateRenderablesUi(renderables || []);
        } catch (err) {
            if (token !== this.loadCounter) return;
            const message = err instanceof Error ? err.message : String(err);
            // If the document has no renderables, the viewer may reject or return empty.
            if (/no renderable/i.test(message)) {
                this.updateRenderablesUi([]);
            } else {
                this.callbacks.onViewerError(message);
            }
        }
    }

    layout(): void {
        this.xmlEditor.layout();
    }

    private updateRenderablesUi(renderables: Array<{ name: string; type: string }>): void {
        if (renderables.length === 0) {
            this.noRenderableBanner.classList.remove('hidden');
            this.renderableBadge.textContent = '0 renderables';
            this.renderableBadge.className = 'pill pill-muted';
        } else {
            this.noRenderableBanner.classList.add('hidden');
            this.renderableBadge.textContent =
                renderables.length === 1
                    ? renderables[0].name || '1 renderable'
                    : `${renderables.length} renderables`;
            this.renderableBadge.className = 'pill pill-ok';
        }
    }

    private downloadXml(): void {
        const xml = this.xmlEditor.getValue();
        if (!xml.trim()) return;
        const blob = new Blob([xml], { type: 'application/xml' });
        const url = URL.createObjectURL(blob);
        const a = document.createElement('a');
        a.href = url;
        a.download = 'shader.mtlx';
        a.click();
        URL.revokeObjectURL(url);
    }
}
