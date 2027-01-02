import * as monaco from 'monaco-editor';
import { registerSlxIntellisense, updateMacroDecorations } from './editor/intellisense';
import { monacoThemeFor, registerSlxMonaco, SLX_LANGUAGE_ID, type SyntaxDataFile } from './editor/monacoSetup';
import { BrowserSlxLanguage } from './editor/slxLanguage';
import { OutputPane } from './preview/outputPane';
import { TextureManager } from './preview/textureManager';
import {
    detectDefaultTheme,
    loadPersistedState,
    mergeCompileSettings,
    savePersistedState,
} from './storage';
import type {
    CompileSettings,
    DocEntry,
    ExampleEntry,
    GlobalOverride,
    MacroDefinition,
    OutputMode,
    ProblemEntry,
    ThemeMode,
} from './types';
import { DocsDrawer } from './ui/docsDrawer';
import { ProblemsPanel } from './ui/problemsPanel';
import { SettingsDialog } from './ui/settingsDialog';
import { initHorizontalSplitter, initVerticalSplitter } from './ui/splitters';
import { MxslcEngineClient, SlxCompileError } from './worker/engineClient';
import './styles.css';

const DEFAULT_FALLBACK_CODE = `// Welcome to the ShadingLanguageX (SLX) Mini-IDE!
surfaceshader goldsurf = standard_surface();
goldsurf.base_color = color3{1.059, 0.773, 0.307};
goldsurf.specular_color = color3{1.001, 0.985, 0.523};
goldsurf.specular_roughness = 0.05;
goldsurf.metalness = 1.0;

material goldmat = surfacematerial(goldsurf);
`;

const IMAGE_EXT_RE = /\.(png|jpe?g|webp|gif|bmp|tif|tiff|exr|hdr|tga|ktx2)$/i;

interface SaveFilePickerOptions {
    suggestedName?: string;
    types?: Array<{ description?: string; accept: Record<string, string[]> }>;
}

interface FileSystemWritableFileStream {
    write(data: string | Blob): Promise<void>;
    close(): Promise<void>;
}

interface FileSystemFileHandle {
    name: string;
    createWritable(): Promise<FileSystemWritableFileStream>;
}

async function saveTextWithDialog(
    content: string,
    suggestedName: string,
    description: string,
    mimeType: string,
    extensions: string[],
): Promise<string | null> {
    const picker = (
        window as unknown as {
            showSaveFilePicker?: (options?: SaveFilePickerOptions) => Promise<FileSystemFileHandle>;
        }
    ).showSaveFilePicker;

    if (typeof picker === 'function') {
        try {
            const handle = await picker({
                suggestedName,
                types: [{ description, accept: { [mimeType]: extensions } }],
            });
            const writable = await handle.createWritable();
            await writable.write(content);
            await writable.close();
            return handle.name;
        } catch (err) {
            if (err instanceof DOMException && err.name === 'AbortError') {
                return null;
            }
            throw err;
        }
    }

    // Fallback for browsers without showSaveFilePicker (e.g. Firefox / Safari).
    const chosen = window.prompt('Save file as:', suggestedName);
    if (chosen === null) return null;
    const fileName = chosen.trim() || suggestedName;
    const blob = new Blob([content], { type: `${mimeType};charset=utf-8` });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = fileName;
    a.click();
    URL.revokeObjectURL(url);
    return fileName;
}

function buildPlaceholderSvg(example: ExampleEntry): string {
    const palettes: Record<string, [string, string, string]> = {
        '01_bricks': ['#6e2418', '#9c3624', '#a89f94'],
        '02_marble': ['#e6e4de', '#b8b9be', '#3a3f4a'],
        '03_hex_tiles': ['#1e2228', '#2a3038', '#1ab3ff'],
        '04_tartan': ['#0c3a1a', '#0c173d', '#991818'],
        '05_car_paint': ['#b30d05', '#4f0820', '#1f0226'],
        '06_interior_mapping': ['#161b24', '#263042', '#f0b84d'],
    };
    const [c1, c2, c3] = palettes[example.id] ?? ['#1f2937', '#334155', '#4c8dff'];
    const uid = example.id.replace(/[^a-zA-Z0-9_-]/g, '');
    return `
        <svg viewBox="0 0 320 200" xmlns="http://www.w3.org/2000/svg" aria-hidden="true">
            <defs>
                <linearGradient id="bg-${uid}" x1="0" y1="0" x2="1" y2="1">
                    <stop offset="0%" stop-color="${c1}" />
                    <stop offset="100%" stop-color="${c2}" />
                </linearGradient>
                <radialGradient id="orb-${uid}" cx="38%" cy="32%" r="60%">
                    <stop offset="0%" stop-color="${c3}" stop-opacity="0.95" />
                    <stop offset="55%" stop-color="${c2}" stop-opacity="0.9" />
                    <stop offset="100%" stop-color="${c1}" stop-opacity="1" />
                </radialGradient>
            </defs>
            <rect width="320" height="200" fill="url(#bg-${uid})" opacity="0.45" />
            <circle cx="160" cy="100" r="62" fill="url(#orb-${uid})" />
            <ellipse cx="140" cy="76" rx="18" ry="10" fill="#ffffff" opacity="0.22" transform="rotate(-22 140 76)" />
        </svg>
    `;
}

async function fetchJson<T>(url: string, fallback: T): Promise<T> {
    try {
        const res = await fetch(url);
        if (!res.ok) return fallback;
        return (await res.json()) as T;
    } catch {
        return fallback;
    }
}

async function bootstrap(): Promise<void> {
    const persisted = loadPersistedState();
    let theme: ThemeMode = detectDefaultTheme();
    let autoCompile: boolean = persisted.autoCompile ?? true;
    let outputMode: OutputMode = persisted.outputMode === 'xml' ? 'xml' : 'preview';
    let settings: CompileSettings = mergeCompileSettings(persisted.settings);
    let macros: MacroDefinition[] = persisted.macros ?? [];
    let globals: GlobalOverride[] = persisted.globals ?? [];

    let slxEditor: monaco.editor.IStandaloneCodeEditor | null = null;
    let outputPaneRef: OutputPane | null = null;
    let settingsDialogRef: SettingsDialog | null = null;
    const persist = () => {
        savePersistedState({
            code: slxEditor?.getValue(),
            settings,
            macros,
            globals,
            outputMode,
            autoCompile,
        });
    };

    document.documentElement.dataset.theme = theme;

    const problemsPanel = new ProblemsPanel(
        document.getElementById('bottom-panel')!,
        (line) => {
            if (!slxEditor) return;
            settingsDialogRef?.setInputTab('code');
            slxEditor.revealLineInCenter(line);
            slxEditor.setPosition({ lineNumber: line, column: 1 });
            slxEditor.focus();
        },
        () => {
            slxEditor?.layout();
            outputPaneRef?.layout();
        },
    );

    const dataBaseUrl = new URL('./data/', window.location.href).href;
    const libUrl = new URL('./lib/JsMxslc.js', window.location.href).href;

    problemsPanel.log('info', 'Loading SLX language data and documentation...');

    const [language, syntax, examples, docs] = await Promise.all([
        BrowserSlxLanguage.load(dataBaseUrl),
        fetchJson<SyntaxDataFile | null>(new URL('syntax.json', dataBaseUrl).href, null),
        fetchJson<ExampleEntry[]>(new URL('examples.json', dataBaseUrl).href, []),
        fetchJson<DocEntry[]>(new URL('docs.json', dataBaseUrl).href, []),
    ]);

    if (!syntax) {
        throw new Error('Failed to load syntax.json (TextMate grammar and theme rules).');
    }
    await registerSlxMonaco(syntax);

    const activeExternalMacros = () => macros.filter((m) => m.enabled && m.name.trim()).map((m) => m.name.trim());

    registerSlxIntellisense({
        language,
        getVersion: () => settings.version,
        getExternalMacros: activeExternalMacros,
    });

    // Populate Examples gallery modal (Houdini plugin examples)
    const examplesModal = document.getElementById('examples-modal')!;
    const examplesGrid = document.getElementById('examples-grid')!;
    const openExamplesModal = () => examplesModal.classList.remove('hidden');
    const closeExamplesModal = () => examplesModal.classList.add('hidden');

    examplesGrid.innerHTML = '';
    for (const ex of examples) {
        const card = document.createElement('button');
        card.className = 'example-card';
        card.type = 'button';
        card.dataset.exampleId = ex.id;

        const thumbWrap = document.createElement('div');
        thumbWrap.className = 'example-thumb-wrap';
        if (ex.image) {
            const img = document.createElement('img');
            img.src = new URL(`./${ex.image}`, window.location.href).href;
            img.alt = ex.name;
            img.loading = 'lazy';
            thumbWrap.appendChild(img);
        } else {
            thumbWrap.innerHTML = buildPlaceholderSvg(ex);
            const tag = document.createElement('span');
            tag.className = 'example-placeholder-tag';
            tag.textContent = 'Placeholder';
            thumbWrap.appendChild(tag);
        }

        const footer = document.createElement('div');
        footer.className = 'example-card-footer';

        const title = document.createElement('span');
        title.className = 'example-card-title';
        title.textContent = ex.name;

        footer.append(title);
        card.append(thumbWrap, footer);
        examplesGrid.appendChild(card);
    }

    const defaultExample = examples.find((e) => e.id === '02_marble') ?? examples[0];
    const initialCode = persisted.code ?? defaultExample?.code ?? DEFAULT_FALLBACK_CODE;

    slxEditor = monaco.editor.create(document.getElementById('slx-editor-host')!, {
        value: initialCode,
        language: SLX_LANGUAGE_ID,
        theme: monacoThemeFor(theme),
        automaticLayout: true,
        minimap: { enabled: false },
        fontSize: 13,
        lineHeight: 20,
        scrollBeyondLastLine: false,
        wordWrap: 'off',
        tabSize: 4,
        insertSpaces: true,
        detectIndentation: false,
        renderLineHighlight: 'line',
        bracketPairColorization: { enabled: false },
        guides: { bracketPairs: false },
        suggestOnTriggerCharacters: true,
        quickSuggestions: { other: true, comments: false, strings: false },
        parameterHints: { enabled: true },
        padding: { top: 8 },
    });

    slxEditor.getModel()?.updateOptions({
        tabSize: 4,
        indentSize: 4,
        insertSpaces: true,
        bracketColorizationOptions: {
            enabled: false,
            independentColorPoolPerBracketType: false,
        },
    });

    let macroDecorationIds: string[] = [];
    const refreshMacroDecorations = () => {
        if (!slxEditor) return;
        macroDecorationIds = updateMacroDecorations(slxEditor, macroDecorationIds, activeExternalMacros());
    };
    refreshMacroDecorations();

    const insertAtCursor = (snippet: string) => {
        if (!slxEditor) return;
        settingsDialogRef?.setInputTab('code');
        const selection = slxEditor.getSelection();
        if (!selection) return;
        slxEditor.executeEdits('slx-ide', [{ range: selection, text: snippet, forceMoveMarkers: true }]);
        slxEditor.focus();
    };

    // Engine client
    const engine = new MxslcEngineClient();
    let compileSeq = 0;
    let debounceTimer: number | null = null;

    // Texture manager
    const textureManager = new TextureManager(
        document.getElementById('textures-modal')!,
        document.getElementById('textures-badge'),
        {
            onChange: () => {
                settingsDialog.refreshTextures();
                scheduleCompile(120);
            },
            onInsertSnippet: insertAtCursor,
            onLog: (level, msg) => problemsPanel.log(level, msg),
        },
    );

    // Output pane (<materialx-viewer> + XML editor)
    const outputPane = new OutputPane(
        document.getElementById('output-pane')!,
        theme,
        outputMode,
        {
            onViewerError: (message) => {
                problemsPanel.addViewerProblem(message);
                problemsPanel.log('warning', `3D Viewer: ${message}`);
            },
            onViewerReady: (ver) => {
                problemsPanel.log('success', `MaterialX 3D viewer ready${ver ? ` (v${ver})` : ''}.`);
            },
            onModeChange: (mode) => {
                outputMode = mode;
                persist();
            },
        },
    );
    outputPaneRef = outputPane;

    const decompileMenuBtn = document.getElementById('menu-decompile-now') as HTMLButtonElement | null;
    const runDecompile = async (mtlxSource?: string) => {
        const trimmed = (mtlxSource ?? outputPane.getXml()).trim();
        if (!trimmed) {
            problemsPanel.log('warning', 'MaterialX XML is empty — nothing to decompile.');
            return;
        }
        if (decompileMenuBtn) decompileMenuBtn.disabled = true;
        problemsPanel.log('info', 'Decompiling MaterialX XML → SLX...');
        try {
            const { slx, elapsedMs } = await engine.decompile(trimmed);
            slxEditor!.setValue(slx);
            problemsPanel.log('success', `Decompiled MaterialX → SLX (${elapsedMs.toFixed(0)} ms).`);
            void runCompile();
        } catch (err) {
            const msg = err instanceof Error ? err.message : String(err);
            problemsPanel.log('error', `Decompile failed: ${msg}`);
        } finally {
            if (decompileMenuBtn) decompileMenuBtn.disabled = false;
        }
    };

    // Compile Options dialog + Input pane Globals/Macros tabs
    const settingsDialog = new SettingsDialog(
        document.getElementById('settings-modal')!,
        document.getElementById('editor-pane')!,
        null,
        settings,
        globals,
        macros,
        {
            onSettingsChange: (next) => {
                const versionChanged = next.version !== settings.version;
                settings = next;
                outputPane.setMaterialXVersion(settings.version);
                if (versionChanged) {
                    docsDrawer.refreshMaterialXVersion();
                }
                persist();
                scheduleCompile(80);
            },
            onGlobalsChange: (next) => {
                globals = next;
                persist();
                scheduleCompile(80);
            },
            onMacrosChange: (next) => {
                macros = next;
                refreshMacroDecorations();
                persist();
                scheduleCompile(80);
            },
            onInputTabChange: (tab) => {
                if (tab === 'code') {
                    requestAnimationFrame(() => slxEditor?.layout());
                }
            },
            getTexturePaths: () => textureManager.getPaths(),
            getCapabilities: () => engine.capabilities,
        },
    );
    settingsDialogRef = settingsDialog;
    settingsDialog.setAvailableVersions(language.versions);
    outputPane.setMaterialXVersion(settings.version);

    // Docs tabs (docked inside bottom panel: SLX Markdown + MaterialX Node Reference)
    const docsDrawer = new DocsDrawer(document.getElementById('bottom-panel')!, language, docs, {
        getVersion: () => settings.version,
        onTryCode: (code) => {
            settingsDialog.setInputTab('code');
            slxEditor!.setValue(code);
            scheduleCompile(60);
        },
        onInsertSnippet: insertAtCursor,
        onShowTab: (tab) => problemsPanel.openDocsTab(tab),
    });

    // Compilation pipeline
    const setEditorMarkers = (problems: ProblemEntry[]) => {
        const model = slxEditor?.getModel();
        if (!model) return;
        const maxLine = model.getLineCount();
        const markers: monaco.editor.IMarkerData[] = problems
            .filter((p) => p.source === 'compiler')
            .map((p) => {
                const line = Math.min(maxLine, Math.max(1, p.line ?? 1));
                const lineText = model.getLineContent(line);
                const firstNonWs = lineText.search(/\S/);
                const startColumn = firstNonWs >= 0 ? firstNonWs + 1 : 1;
                const endColumn = Math.max(startColumn + 1, lineText.length + 1);
                return {
                    severity: monaco.MarkerSeverity.Error,
                    startLineNumber: line,
                    startColumn,
                    endLineNumber: line,
                    endColumn,
                    message: `[${p.category}] ${p.message}`,
                    source: 'mxslc',
                };
            });
        monaco.editor.setModelMarkers(model, 'mxslc', markers);
    };

    const runCompile = async (forceReload = false) => {
        if (!slxEditor) return;
        const source = slxEditor.getValue();
        const seq = ++compileSeq;

        if (!source.trim()) {
            setEditorMarkers([]);
            problemsPanel.setCompilerProblems([]);
            outputPane.setXml('');
            return;
        }

        try {
            const res = await engine.compile(source, settings, macros, settingsDialog.getActiveGlobals());
            if (seq !== compileSeq) return;

            setEditorMarkers([]);
            problemsPanel.setCompilerProblems([]);
            problemsPanel.clearViewerProblems();
            settingsDialog.updateReflected(res.globals, res.functions);
            globals = settingsDialog.getActiveGlobals();
            persist();

            await outputPane.updateCompiledOutput(
                res.mtlx,
                textureManager.toBlobMap(),
                textureManager.getRevision(),
                forceReload,
            );
            if (seq !== compileSeq) return;

            problemsPanel.log(
                'success',
                `Compiled SLX → MaterialX ${settings.version} (${res.mtlx.length} chars, ${res.elapsedMs.toFixed(0)} ms).`,
            );
        } catch (err) {
            if (seq !== compileSeq) return;

            if (err instanceof SlxCompileError) {
                if (err.globals.length > 0 || err.functions.length > 0) {
                    settingsDialog.updateReflected(err.globals, err.functions);
                }
                const problems: ProblemEntry[] = err.errors.map((e) => ({
                    source: 'compiler',
                    severity: 'error',
                    category: e.category || 'Compile error',
                    message: e.message,
                    line: e.line,
                    file: e.file,
                }));
                setEditorMarkers(problems);
                problemsPanel.setCompilerProblems(problems);
                outputPane.setStale(true);
                problemsPanel.log('error', err.message);
            } else {
                const msg = err instanceof Error ? err.message : String(err);
                const problem: ProblemEntry = {
                    source: 'compiler',
                    severity: 'error',
                    category: 'Error',
                    message: msg,
                };
                setEditorMarkers([problem]);
                problemsPanel.setCompilerProblems([problem]);
                outputPane.setStale(true);
                problemsPanel.log('error', msg);
            }
        }
    };

    const scheduleCompile = (delayMs = 300) => {
        if (debounceTimer !== null) {
            window.clearTimeout(debounceTimer);
            debounceTimer = null;
        }
        if (!autoCompile) return;
        debounceTimer = window.setTimeout(() => {
            debounceTimer = null;
            void runCompile();
        }, delayMs);
    };

    // Export helpers (native Save As dialog when supported)
    const exportSlx = async () => {
        const content = slxEditor?.getValue() ?? '';
        try {
            const saved = await saveTextWithDialog(
                content,
                'shader.mxsl',
                'ShadingLanguageX Source',
                'text/plain',
                ['.mxsl', '.slx'],
            );
            if (saved) problemsPanel.log('success', `Saved SLX to ${saved}.`);
        } catch (err) {
            const msg = err instanceof Error ? err.message : String(err);
            problemsPanel.log('error', `Save .mxsl failed: ${msg}`);
        }
    };

    const exportMtlx = async () => {
        let xml = outputPane.getXml();
        if (!xml.trim()) {
            await runCompile();
            xml = outputPane.getXml();
        }
        if (!xml.trim()) {
            problemsPanel.log('warning', 'No compiled MaterialX XML to save.');
            return;
        }
        try {
            const saved = await saveTextWithDialog(
                xml,
                'shader.mtlx',
                'MaterialX Document',
                'application/xml',
                ['.mtlx', '.xml'],
            );
            if (saved) problemsPanel.log('success', `Saved MaterialX to ${saved}.`);
        } catch (err) {
            const msg = err instanceof Error ? err.message : String(err);
            problemsPanel.log('error', `Save .mtlx failed: ${msg}`);
        }
    };

    // Editor change listener
    slxEditor.onDidChangeModelContent(() => {
        refreshMacroDecorations();
        persist();
        scheduleCompile(320);
    });

    // Keyboard shortcuts in Monaco
    slxEditor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.Enter, () => {
        void runCompile(true);
    });
    slxEditor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.KeyO, () => {
        triggerFileOpen();
    });
    slxEditor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.KeyS, () => {
        void exportSlx();
    });
    slxEditor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyMod.Shift | monaco.KeyCode.KeyS, () => {
        void exportMtlx();
    });

    // Follow OS color scheme changes automatically
    window.matchMedia('(prefers-color-scheme: light)').addEventListener('change', (e) => {
        theme = e.matches ? 'light' : 'dark';
        document.documentElement.dataset.theme = theme;
        outputPane.setTheme(theme);
    });

    // Top-bar dropdown menus (File, Compile, Help, Examples)
    const menuContainers = Array.from(document.querySelectorAll<HTMLElement>('.menu-container'));
    let openMenu: HTMLElement | null = null;

    const closeAllMenus = () => {
        for (const mc of menuContainers) {
            mc.classList.remove('open');
            mc.querySelector('.menu-trigger')?.setAttribute('aria-expanded', 'false');
            mc.querySelector('.menu-dropdown')?.classList.add('hidden');
        }
        openMenu = null;
    };

    const openMenuContainer = (mc: HTMLElement) => {
        closeAllMenus();
        mc.classList.add('open');
        mc.querySelector('.menu-trigger')?.setAttribute('aria-expanded', 'true');
        mc.querySelector('.menu-dropdown')?.classList.remove('hidden');
        openMenu = mc;
    };

    for (const mc of menuContainers) {
        const trigger = mc.querySelector<HTMLButtonElement>('.menu-trigger');
        trigger?.addEventListener('click', (e) => {
            e.stopPropagation();
            if (openMenu === mc) {
                closeAllMenus();
            } else {
                openMenuContainer(mc);
            }
        });
        trigger?.addEventListener('mouseenter', () => {
            if (openMenu && openMenu !== mc) {
                openMenuContainer(mc);
            }
        });
    }

    document.addEventListener('click', (e) => {
        if (openMenu && !(e.target as HTMLElement | null)?.closest('.menu-container')) {
            closeAllMenus();
        }
    });

    // Global shortcuts
    window.addEventListener('keydown', (e) => {
        const mod = e.ctrlKey || e.metaKey;
        const key = e.key.toLowerCase();
        if (e.key === 'Escape') {
            closeAllMenus();
            closeExamplesModal();
            settingsDialog.close();
            textureManager.close();
        } else if (mod && key === 'o') {
            e.preventDefault();
            closeAllMenus();
            triggerFileOpen();
        } else if (mod && e.shiftKey && key === 's') {
            e.preventDefault();
            closeAllMenus();
            void exportMtlx();
        } else if (mod && !e.shiftKey && key === 's') {
            e.preventDefault();
            closeAllMenus();
            void exportSlx();
        } else if (mod && e.key === ',') {
            e.preventDefault();
            closeAllMenus();
            settingsDialog.open();
        } else if (mod && e.key === 'Enter') {
            if (!document.activeElement?.closest('#slx-editor-host')) {
                e.preventDefault();
                void runCompile(true);
            }
        }
    });

    // File menu actions
    document.getElementById('menu-open-slx')?.addEventListener('click', () => {
        closeAllMenus();
        triggerFileOpen();
    });
    document.getElementById('menu-export-slx')?.addEventListener('click', () => {
        closeAllMenus();
        void exportSlx();
    });
    document.getElementById('menu-export-mtlx')?.addEventListener('click', () => {
        closeAllMenus();
        void exportMtlx();
    });
    document.getElementById('menu-upload-textures')?.addEventListener('click', () => {
        closeAllMenus();
        textureManager.open();
    });
    document.getElementById('menu-settings')?.addEventListener('click', () => {
        closeAllMenus();
        settingsDialog.open();
    });

    // Quick-action icon buttons (between Help and Examples)
    document.getElementById('btn-quick-settings')?.addEventListener('click', () => {
        closeAllMenus();
        settingsDialog.open();
    });
    document.getElementById('btn-quick-compile')?.addEventListener('click', () => {
        closeAllMenus();
        void runCompile(true);
    });

    // Compile menu actions
    const autoCompileMenuBtn = document.getElementById('menu-auto-compile');
    const autoCompileCheckEl = document.getElementById('menu-auto-compile-check');
    const syncAutoCompileMenu = () => {
        autoCompileMenuBtn?.setAttribute('aria-checked', String(autoCompile));
        if (autoCompileCheckEl) {
            autoCompileCheckEl.textContent = autoCompile ? '✓' : '';
        }
    };
    syncAutoCompileMenu();

    document.getElementById('menu-compile-now')?.addEventListener('click', () => {
        closeAllMenus();
        void runCompile(true);
    });
    decompileMenuBtn?.addEventListener('click', () => {
        closeAllMenus();
        void runDecompile();
    });
    autoCompileMenuBtn?.addEventListener('click', () => {
        autoCompile = !autoCompile;
        syncAutoCompileMenu();
        persist();
        closeAllMenus();
        if (autoCompile) void runCompile();
    });

    // Help menu actions
    document.getElementById('menu-docs-about')?.addEventListener('click', () => {
        closeAllMenus();
        problemsPanel.openDocsTab('about');
    });
    document.getElementById('menu-docs-slx')?.addEventListener('click', () => {
        closeAllMenus();
        docsDrawer.open('slx');
    });
    document.getElementById('menu-docs-mtlx')?.addEventListener('click', () => {
        closeAllMenus();
        docsDrawer.open('mtlx');
    });
    document.getElementById('menu-mtlx-playground')?.addEventListener('click', () => {
        closeAllMenus();
    });

    // Examples gallery dialog actions
    document.getElementById('btn-examples')?.addEventListener('click', () => {
        closeAllMenus();
        openExamplesModal();
    });
    document.getElementById('examples-close-btn')?.addEventListener('click', closeExamplesModal);
    examplesModal.addEventListener('click', (e) => {
        if (e.target === examplesModal) closeExamplesModal();
    });
    examplesGrid.addEventListener('click', (e) => {
        const card = (e.target as HTMLElement | null)?.closest<HTMLButtonElement>('[data-example-id]');
        if (!card) return;
        const id = card.dataset.exampleId;
        closeExamplesModal();
        const ex = examples.find((entry) => entry.id === id);
        if (ex) {
            slxEditor!.setValue(ex.code);
            problemsPanel.log('info', `Loaded example: ${ex.name}`);
            void runCompile();
        }
    });

    // File open (.mxsl and .mtlx only)
    const fileInput = document.getElementById('code-file-input') as HTMLInputElement;
    const triggerFileOpen = () => {
        fileInput.accept = '.mxsl,.mtlx';
        fileInput.value = '';
        fileInput.click();
    };

    const loadCodeFile = (file: File) => {
        const lower = file.name.toLowerCase();
        if (!lower.endsWith('.mxsl') && !lower.endsWith('.mtlx')) {
            problemsPanel.log('warning', `Unsupported file "${file.name}". Only .mxsl and .mtlx files can be opened.`);
            return;
        }
        const reader = new FileReader();
        reader.onload = () => {
            const text = String(reader.result ?? '');
            if (lower.endsWith('.mtlx')) {
                outputPane.setXml(text);
                problemsPanel.log('info', `Opened ${file.name}; decompiling to SLX...`);
                void runDecompile(text);
            } else {
                slxEditor!.setValue(text);
                problemsPanel.log('success', `Opened ${file.name} in SLX editor.`);
                void runCompile();
            }
        };
        reader.readAsText(file);
    };

    fileInput.addEventListener('change', () => {
        const file = fileInput.files?.[0];
        if (!file) return;
        loadCodeFile(file);
    });

    // Drag & drop files anywhere on the workspace
    window.addEventListener('dragover', (e) => {
        if (e.dataTransfer?.types.includes('Files')) e.preventDefault();
    });
    window.addEventListener('drop', (e) => {
        if (!e.dataTransfer?.files || e.dataTransfer.files.length === 0) return;
        const targetEl = e.target as HTMLElement | null;
        if (targetEl?.closest('#textures-dropzone')) return;
        e.preventDefault();

        const images: File[] = [];
        for (const file of Array.from(e.dataTransfer.files)) {
            if (IMAGE_EXT_RE.test(file.name)) {
                images.push(file);
            } else if (/\.(mxsl|mtlx)$/i.test(file.name)) {
                loadCodeFile(file);
            }
        }
        if (images.length > 0) {
            textureManager.addFiles(images);
        }
    });

    // Resizable splitters
    initHorizontalSplitter(
        document.getElementById('main-splitter')!,
        document.getElementById('editor-pane')!,
        document.getElementById('workspace')!,
        () => {
            slxEditor?.layout();
            outputPane.layout();
        },
    );
    initVerticalSplitter(
        document.getElementById('bottom-splitter')!,
        document.getElementById('bottom-panel')!,
        document.getElementById('app-main')!,
        76,
        1,
        () => {
            slxEditor?.layout();
            outputPane.layout();
        },
        (collapsed) => {
            problemsPanel.setCollapsed(collapsed);
        },
    );

    // Boot WASM compiler worker
    problemsPanel.log('info', 'Initializing SLX WebAssembly compiler...');
    try {
        const info = await engine.init(libUrl);
        settingsDialog.syncCapabilities();
        problemsPanel.log(
            'success',
            `SLX WASM compiler ready (${info.keywords.length} keywords, ${info.types.length} types, ${info.functions.length} functions).`,
        );
        await runCompile();
    } catch (err) {
        const msg = err instanceof Error ? err.message : String(err);
        problemsPanel.log('error', `Failed to load WebAssembly compiler: ${msg}`);
        problemsPanel.setCompilerProblems([
            {
                source: 'compiler',
                severity: 'error',
                category: 'WASM Load Error',
                message: `${msg} (Ensure JsMxslc.{js,wasm,data} are in public/lib/ and served over HTTP.)`,
            },
        ]);
    }
}

void bootstrap();
