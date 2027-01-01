import {
    DEFAULT_COMPILE_SETTINGS,
    type CompileSettings,
    type GlobalOverride,
    type MacroDefinition,
    type OutputMode,
    type ThemeMode,
} from './types';

const STORAGE_KEY = 'slx_browser_ide_v1';
const CURRENT_SETTINGS_VERSION = 2;

export interface PersistedState {
    settingsVersion?: number;
    code?: string;
    settings?: Partial<CompileSettings>;
    macros?: MacroDefinition[];
    globals?: GlobalOverride[];
    theme?: ThemeMode;
    outputMode?: OutputMode;
    autoCompile?: boolean;
}

export function loadPersistedState(): PersistedState {
    try {
        const raw = localStorage.getItem(STORAGE_KEY);
        if (!raw) return {};
        const parsed = JSON.parse(raw) as PersistedState;
        if (!parsed || typeof parsed !== 'object') return {};

        if ((parsed.settingsVersion ?? 1) < CURRENT_SETTINGS_VERSION) {
            if (parsed.settings) {
                if (parsed.settings.defaultFunctionBehaviour === 'NodeDef') {
                    parsed.settings.defaultFunctionBehaviour = 'Inline';
                }
                parsed.settings.decompileHints = false;
                parsed.settings.errorOnMissingGlobals = false;
                parsed.settings.errorOnUnusedGlobals = false;
            }
            if (Array.isArray(parsed.globals)) {
                parsed.globals = (parsed.globals as Array<GlobalOverride & { enabled?: boolean }>)
                    .filter((g) => g.modified === true || g.enabled === true)
                    .map((g) => ({
                        name: g.name,
                        type: g.type,
                        value: g.value,
                        modified: true,
                    }));
            }
        }
        return parsed;
    } catch {
        return {};
    }
}

export function savePersistedState(state: PersistedState): void {
    try {
        localStorage.setItem(
            STORAGE_KEY,
            JSON.stringify({
                ...state,
                settingsVersion: CURRENT_SETTINGS_VERSION,
            }),
        );
    } catch {
        // Ignore quota / private browsing errors
    }
}

export function clearPersistedState(): void {
    try {
        localStorage.removeItem(STORAGE_KEY);
    } catch {
        // ignore
    }
}

export function mergeCompileSettings(saved?: Partial<CompileSettings>): CompileSettings {
    return {
        ...DEFAULT_COMPILE_SETTINGS,
        ...(saved || {}),
    };
}

export function detectDefaultTheme(): ThemeMode {
    if (typeof window !== 'undefined' && window.matchMedia?.('(prefers-color-scheme: light)').matches) {
        return 'light';
    }
    return 'dark';
}
