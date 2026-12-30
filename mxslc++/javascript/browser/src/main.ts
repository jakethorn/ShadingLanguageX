import * as monaco from 'monaco-editor';
import { registerSlxIntellisense, updateMacroDecorations } from './editor/intellisense';
import { monacoThemeFor, registerSlxMonaco, SLX_LANGUAGE_ID } from './editor/monacoSetup';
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
    let theme: ThemeMode = persisted.theme ?? detectDefaultTheme();
    let autoCompile: boolean = persisted.autoCompile ?? true;
    let outputMode: OutputMode = persisted.outputMode ?? 'preview';
    let settings: CompileSettings = mergeCompileSettings(persisted.settings);
    let macros: MacroDefinition[] = persisted.macros ?? [];
    let globals: GlobalOverride[] = persisted.globals ?? [];

    const applyTheme = (next: ThemeMode) => {
        theme = next;
        document.documentElement.dataset.theme = next;
        const themeBtn = document.getElementById('btn-theme');
        if (themeBtn) {
            themeBtn.textContent = next === 'dark' ? '☀ Light' : '☾ Dark';
            themeBtn.title = `Switch to ${next === 'dark' ? 'light' : 'dark'} theme`;
        }
        persist();
    };

    let slxEditor: monaco.editor.IStandaloneCodeEditor | null = null;
    const persist = () => {
        savePersistedState({
            code: slxEditor?.getValue(),
            settings,
            macros,
            globals,
            theme,
            outputMode,
            autoCompile,
        });
    };

    document.documentElement.dataset.theme = theme;

    // Status pill helper
    const statusPill = document.getElementById('compiler-status-pill')!;
    const setStatus = (text: string, variant: 'loading' | 'ok' | 'error' | 'busy') => {
        statusPill.textContent = text;
        statusPill.className = `pill status-pill status-${variant}`;
    };

    const problemsPanel = new ProblemsPanel(document.getElementById('bottom-panel')!, (line) => {
        if (!slxEditor) return;
        slxEditor.revealLineInCenter(line);
        slxEditor.setPosition({ lineNumber: line, column: 1 });
        slxEditor.focus();
    });

    const dataBaseUrl = new URL('./data/', window.location.href).href;
    const libUrl = new URL('./lib/JsMxslc.js', window.location.href).href;

    problemsPanel.log('info', 'Loading SLX language data and documentation...');

    const [language, examples, docs] = await Promise.all([
        BrowserSlxLanguage.load(dataBaseUrl),
        fetchJson<ExampleEntry[]>(new URL('examples.json', dataBaseUrl).href, []),
        fetchJson<DocEntry[]>(new URL('docs.json', dataBaseUrl).href, []),
    ]);

    registerSlxMonaco(language);

    const activeExternalMacros = () => macros.filter((m) => m.enabled && m.name.trim()).map((m) => m.name.trim());

    registerSlxIntellisense({
        language,
        getVersion: () => settings.version,
        getExternalMacros: activeExternalMacros,
    });

    // Populate examples dropdown
    const exampleSelect = document.getElementById('example-select') as HTMLSelectElement;
    exampleSelect.innerHTML = '<option value="">Examples...</option>';
    const byCategory = new Map<string, ExampleEntry[]>();
    for (const ex of examples) {
        const list = byCategory.get(ex.category) ?? [];
        list.push(ex);
        byCategory.set(ex.category, list);
    }
    for (const [cat, list] of byCategory) {
        const group = document.createElement('optgroup');
        group.label = cat;
        for (const ex of list) {
            const opt = document.createElement('option');
            opt.value = ex.id;
            opt.textContent = ex.name;
            opt.title = ex.description;
            group.appendChild(opt);
        }
        exampleSelect.appendChild(group);
    }

    const initialCode = persisted.code ?? examples[0]?.code ?? DEFAULT_FALLBACK_CODE;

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
        renderLineHighlight: 'line',
        bracketPairColorization: { enabled: false },
        suggestOnTriggerCharacters: true,
        quickSuggestions: { other: true, comments: false, strings: false },
        parameterHints: { enabled: true },
        padding: { top: 8 },
    });

    let macroDecorationIds: string[] = [];
    const refreshMacroDecorations = () => {
        if (!slxEditor) return;
        macroDecorationIds = updateMacroDecorations(slxEditor, macroDecorationIds, activeExternalMacros());
    };
    refreshMacroDecorations();

    const insertAtCursor = (snippet: string) => {
        if (!slxEditor) return;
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
            onDecompileRequested: async (mtlx) => {
                const trimmed = mtlx.trim();
                if (!trimmed) {
                    problemsPanel.log('warning', 'MaterialX XML editor is empty.');
                    return;
                }
                outputPane.setDecompiling(true);
                setStatus('Decompiling...', 'busy');
                problemsPanel.log('info', 'Decompiling MaterialX XML → SLX...');
                try {
                    const { slx, elapsedMs } = await engine.decompile(trimmed);
                    slxEditor!.setValue(slx);
                    problemsPanel.log('success', `Decompiled MaterialX → SLX (${elapsedMs.toFixed(0)} ms).`);
                    setStatus('Ready', 'ok');
                    scheduleCompile(150);
                } catch (err) {
                    const msg = err instanceof Error ? err.message : String(err);
                    problemsPanel.log('error', `Decompile failed: ${msg}`);
                    setStatus('Decompile failed', 'error');
                } finally {
                    outputPane.setDecompiling(false);
                }
            },
            onCancelDecompile: () => {
                engine.cancelActiveWork();
                outputPane.setDecompiling(false);
                problemsPanel.log('warning', 'Decompilation cancelled; compiler worker will reinitialize on next compile.');
                setStatus('Cancelled', 'loading');
            },
            onLoadMtlxFile: () => triggerFileOpen('mtlx'),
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
            onLog: (level, msg) => problemsPanel.log(level, msg),
        },
    );

    // Settings dialog (Compile Options + Globals + Macros)
    const settingsDialog = new SettingsDialog(
        document.getElementById('settings-modal')!,
        document.getElementById('settings-badge'),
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
            getTexturePaths: () => textureManager.getPaths(),
            getCapabilities: () => engine.capabilities,
        },
    );
    settingsDialog.setAvailableVersions(language.versions);
    outputPane.setMaterialXVersion(settings.version);

    // Docs drawer (SLX Markdown + MaterialX Node Reference)
    const docsDrawer = new DocsDrawer(document.getElementById('docs-drawer')!, language, docs, {
        getVersion: () => settings.version,
        onTryCode: (code) => {
            slxEditor!.setValue(code);
            scheduleCompile(60);
        },
        onInsertSnippet: insertAtCursor,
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

    const runCompile = async () => {
        if (!slxEditor) return;
        const source = slxEditor.getValue();
        const seq = ++compileSeq;

        if (!source.trim()) {
            setEditorMarkers([]);
            problemsPanel.setCompilerProblems([]);
            outputPane.setXml('');
            setStatus('Empty', 'ok');
            return;
        }

        setStatus('Compiling...', 'busy');
        try {
            const res = await engine.compile(source, settings, macros, settingsDialog.getActiveGlobals());
            if (seq !== compileSeq) return;

            setEditorMarkers([]);
            problemsPanel.setCompilerProblems([]);
            problemsPanel.clearViewerProblems();
            settingsDialog.updateReflected(res.globals, res.functionNames);

            await outputPane.updateCompiledOutput(res.mtlx, textureManager.toBlobMap());
            if (seq !== compileSeq) return;

            setStatus(`Compiled (${res.elapsedMs.toFixed(0)} ms)`, 'ok');
            problemsPanel.log(
                'success',
                `Compiled SLX → MaterialX ${settings.version} (${res.mtlx.length} chars, ${res.elapsedMs.toFixed(0)} ms).`,
            );
        } catch (err) {
            if (seq !== compileSeq) return;

            if (err instanceof SlxCompileError) {
                if (err.globals.length > 0 || err.functionNames.length > 0) {
                    settingsDialog.updateReflected(err.globals, err.functionNames);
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
                setStatus(`${problems.length} error${problems.length === 1 ? '' : 's'}`, 'error');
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
                setStatus('Error', 'error');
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

    // Editor change listener
    slxEditor.onDidChangeModelContent(() => {
        refreshMacroDecorations();
        persist();
        scheduleCompile(320);
    });

    // Keyboard shortcuts in Monaco
    slxEditor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.Enter, () => {
        void runCompile();
    });
    slxEditor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.KeyS, () => {
        void runCompile();
    });

    // Global shortcuts
    window.addEventListener('keydown', (e) => {
        if (e.key === 'Escape') {
            settingsDialog.close();
            textureManager.close();
            docsDrawer.close();
        } else if ((e.ctrlKey || e.metaKey) && e.key === ',') {
            e.preventDefault();
            settingsDialog.open();
        }
    });

    // Toolbar controls
    const autoCompileCheck = document.getElementById('toggle-auto-compile') as HTMLInputElement;
    autoCompileCheck.checked = autoCompile;
    autoCompileCheck.addEventListener('change', () => {
        autoCompile = autoCompileCheck.checked;
        persist();
        if (autoCompile) void runCompile();
    });

    document.getElementById('btn-compile')?.addEventListener('click', () => void runCompile());
    document.getElementById('btn-settings')?.addEventListener('click', () => settingsDialog.open());
    document.getElementById('btn-textures')?.addEventListener('click', () => textureManager.open());
    document.getElementById('btn-docs')?.addEventListener('click', () => docsDrawer.open());
    document.getElementById('btn-theme')?.addEventListener('click', () => {
        const next: ThemeMode = theme === 'dark' ? 'light' : 'dark';
        applyTheme(next);
        outputPane.setTheme(next);
    });
    applyTheme(theme);

    exampleSelect.addEventListener('change', () => {
        const id = exampleSelect.value;
        if (!id) return;
        const ex = examples.find((item) => item.id === id);
        if (ex) {
            slxEditor!.setValue(ex.code);
            problemsPanel.log('info', `Loaded example: ${ex.name}`);
            void runCompile();
        }
        exampleSelect.value = '';
    });

    // File open & download (.mxsl / .mtlx)
    const fileInput = document.getElementById('code-file-input') as HTMLInputElement;
    let fileTarget: 'slx' | 'mtlx' = 'slx';
    const triggerFileOpen = (target: 'slx' | 'mtlx') => {
        fileTarget = target;
        fileInput.accept = target === 'slx' ? '.mxsl,.slx,.txt' : '.mtlx,.xml';
        fileInput.value = '';
        fileInput.click();
    };

    document.getElementById('btn-open-slx')?.addEventListener('click', () => triggerFileOpen('slx'));
    document.getElementById('btn-download-slx')?.addEventListener('click', () => {
        const blob = new Blob([slxEditor!.getValue()], { type: 'text/plain;charset=utf-8' });
        const url = URL.createObjectURL(blob);
        const a = document.createElement('a');
        a.href = url;
        a.download = 'shader.mxsl';
        a.click();
        URL.revokeObjectURL(url);
    });

    fileInput.addEventListener('change', () => {
        const file = fileInput.files?.[0];
        if (!file) return;
        const reader = new FileReader();
        reader.onload = () => {
            const text = String(reader.result ?? '');
            if (fileTarget === 'slx') {
                slxEditor!.setValue(text);
                problemsPanel.log('success', `Opened ${file.name} in SLX editor.`);
                void runCompile();
            } else {
                outputPane.setXml(text);
                outputPane.setMode('xml');
                problemsPanel.log('success', `Loaded ${file.name} into MaterialX XML pane.`);
            }
        };
        reader.readAsText(file);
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
            } else if (/\.(mxsl|slx)$/i.test(file.name)) {
                file.text().then((text) => {
                    slxEditor!.setValue(text);
                    problemsPanel.log('success', `Dropped ${file.name} into SLX editor.`);
                    void runCompile();
                });
            } else if (/\.(mtlx|xml)$/i.test(file.name)) {
                file.text().then((text) => {
                    outputPane.setXml(text);
                    outputPane.setMode('xml');
                    problemsPanel.log('success', `Dropped ${file.name} into MaterialX XML pane.`);
                });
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
        0.5,
        () => {
            slxEditor?.layout();
            outputPane.layout();
        },
    );

    // Boot WASM compiler worker
    setStatus('Loading WASM...', 'loading');
    problemsPanel.log('info', 'Initializing SLX WebAssembly compiler...');
    try {
        const info = await engine.init(libUrl);
        problemsPanel.log(
            'success',
            `SLX WASM compiler ready (${info.keywords.length} keywords, ${info.typeNames.length} types, ${info.functionNames.length} functions).`,
        );
        await runCompile();
    } catch (err) {
        const msg = err instanceof Error ? err.message : String(err);
        setStatus('WASM unavailable', 'error');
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
