import {
    DEFAULT_COMPILE_SETTINGS,
    type CompileSettings,
    type EngineCapabilities,
    type FunctionBehaviourName,
    type GlobalOverride,
    type MacroDefinition,
    type ReflectedGlobal,
} from '../types';

export interface SettingsDialogCallbacks {
    onSettingsChange: (settings: CompileSettings) => void;
    onGlobalsChange: (globals: GlobalOverride[]) => void;
    onMacrosChange: (macros: MacroDefinition[]) => void;
    getTexturePaths: () => string[];
    getCapabilities: () => EngineCapabilities;
}

const SUPPORTED_GLOBAL_TYPES = [
    'float',
    'integer',
    'boolean',
    'color3',
    'color4',
    'vector2',
    'vector3',
    'vector4',
    'matrix33',
    'matrix44',
    'string',
    'filename',
];

function defaultValueForType(type: string): unknown {
    switch (type) {
        case 'boolean':
        case 'bool':
            return false;
        case 'integer':
        case 'int':
            return 0;
        case 'float':
            return 0.0;
        case 'string':
        case 'filename':
            return '';
        case 'vector2':
        case 'vec2':
            return [0, 0];
        case 'vector3':
        case 'vec3':
            return [0, 0, 0];
        case 'color3':
            return [1, 1, 1];
        case 'vector4':
        case 'vec4':
            return [0, 0, 0, 1];
        case 'color4':
            return [1, 1, 1, 1];
        case 'matrix33':
        case 'mat3':
            return [
                [1, 0, 0],
                [0, 1, 0],
                [0, 0, 1],
            ];
        case 'matrix44':
        case 'mat4':
            return [
                [1, 0, 0, 0],
                [0, 1, 0, 0],
                [0, 0, 1, 0],
                [0, 0, 0, 1],
            ];
        default:
            return 0;
    }
}

function clamp01(v: number): number {
    return Math.min(1, Math.max(0, Number.isFinite(v) ? v : 0));
}

function rgbToHex(rgb: number[]): string {
    const hex = [0, 1, 2]
        .map((i) => Math.round(clamp01(rgb[i] ?? 0) * 255).toString(16).padStart(2, '0'))
        .join('');
    return `#${hex}`;
}

function hexToRgb(hex: string): [number, number, number] {
    const clean = hex.replace('#', '');
    if (clean.length !== 6) return [1, 1, 1];
    return [
        +(parseInt(clean.slice(0, 2), 16) / 255).toFixed(4),
        +(parseInt(clean.slice(2, 4), 16) / 255).toFixed(4),
        +(parseInt(clean.slice(4, 6), 16) / 255).toFixed(4),
    ];
}

function cloneValue(val: unknown): unknown {
    try {
        return JSON.parse(JSON.stringify(val));
    } catch {
        return val;
    }
}

export class SettingsDialog {
    private activeTab: 'options' | 'globals' | 'macros' = 'options';
    private settings: CompileSettings;
    private reflectedGlobals: ReflectedGlobal[] = [];
    private globalOverrides = new Map<string, GlobalOverride>();
    private macros: MacroDefinition[];
    private availableVersions: string[] = ['1.39.6', '1.39.5', '1.39.4', '1.38.10'];
    private reflectedFunctions: string[] = [];
    private nextMacroId = 1;

    private versionSelect: HTMLSelectElement;
    private funcBehaviourSelect: HTMLSelectElement;
    private reduceCheck: HTMLInputElement;
    private validateCheck: HTMLInputElement;
    private missingGlobalsCheck: HTMLInputElement;
    private unusedGlobalsCheck: HTMLInputElement;
    private decompileHintsCheck: HTMLInputElement;
    private entryFuncInput: HTMLInputElement;
    private entryFuncList: HTMLDataListElement;
    private globalsContainer: HTMLElement;
    private macrosContainer: HTMLElement;
    private globalsCapNotice: HTMLElement;
    private macrosCapNotice: HTMLElement;
    private badgeEl: HTMLElement | null;

    constructor(
        private readonly modalEl: HTMLElement,
        badgeEl: HTMLElement | null,
        initialSettings: CompileSettings,
        initialGlobals: GlobalOverride[],
        initialMacros: MacroDefinition[],
        private readonly callbacks: SettingsDialogCallbacks,
    ) {
        this.badgeEl = badgeEl;
        this.settings = { ...initialSettings };
        this.macros = initialMacros.map((m) => ({ ...m }));
        for (const g of initialGlobals) {
            this.globalOverrides.set(g.name, { ...g, value: cloneValue(g.value) });
        }

        this.versionSelect = modalEl.querySelector('#opt-version')!;
        this.funcBehaviourSelect = modalEl.querySelector('#opt-func-behaviour')!;
        this.reduceCheck = modalEl.querySelector('#opt-reduce-graph')!;
        this.validateCheck = modalEl.querySelector('#opt-validate-graph')!;
        this.missingGlobalsCheck = modalEl.querySelector('#opt-error-missing-globals')!;
        this.unusedGlobalsCheck = modalEl.querySelector('#opt-error-unused-globals')!;
        this.decompileHintsCheck = modalEl.querySelector('#opt-decompile-hints')!;
        this.entryFuncInput = modalEl.querySelector('#opt-entry-function')!;
        this.entryFuncList = modalEl.querySelector('#opt-entry-function-list')!;
        this.globalsContainer = modalEl.querySelector('#globals-list')!;
        this.macrosContainer = modalEl.querySelector('#macros-list')!;
        this.globalsCapNotice = modalEl.querySelector('#globals-capability-notice')!;
        this.macrosCapNotice = modalEl.querySelector('#macros-capability-notice')!;

        // Modal close
        modalEl.querySelector('#settings-close-btn')?.addEventListener('click', () => this.close());
        modalEl.addEventListener('click', (e) => {
            if (e.target === modalEl) this.close();
        });

        // Tabs
        modalEl.querySelectorAll<HTMLButtonElement>('[data-settings-tab]').forEach((btn) => {
            btn.addEventListener('click', () => {
                const tab = btn.dataset.settingsTab as 'options' | 'globals' | 'macros';
                this.setTab(tab);
            });
        });

        // Compile options bindings
        const bindOptions = () => {
            this.settings = {
                version: this.versionSelect.value,
                defaultFunctionBehaviour: this.funcBehaviourSelect.value as FunctionBehaviourName,
                reduceGraph: this.reduceCheck.checked,
                validateGraph: this.validateCheck.checked,
                errorOnMissingGlobals: this.missingGlobalsCheck.checked,
                errorOnUnusedGlobals: this.unusedGlobalsCheck.checked,
                decompileHints: this.decompileHintsCheck.checked,
                entryFunction: this.entryFuncInput.value.trim(),
            };
            this.updateBadge();
            this.callbacks.onSettingsChange({ ...this.settings });
        };

        this.versionSelect.addEventListener('change', bindOptions);
        this.funcBehaviourSelect.addEventListener('change', bindOptions);
        this.reduceCheck.addEventListener('change', bindOptions);
        this.validateCheck.addEventListener('change', bindOptions);
        this.missingGlobalsCheck.addEventListener('change', bindOptions);
        this.unusedGlobalsCheck.addEventListener('change', bindOptions);
        this.decompileHintsCheck.addEventListener('change', bindOptions);
        this.entryFuncInput.addEventListener('change', bindOptions);

        modalEl.querySelector('#opt-reset-btn')?.addEventListener('click', () => {
            this.settings = { ...DEFAULT_COMPILE_SETTINGS };
            this.syncOptionsInputs();
            this.updateBadge();
            this.callbacks.onSettingsChange({ ...this.settings });
        });

        // Add custom global button
        modalEl.querySelector('#btn-add-custom-global')?.addEventListener('click', () => {
            const nameInput = modalEl.querySelector<HTMLInputElement>('#custom-global-name')!;
            const typeSelect = modalEl.querySelector<HTMLSelectElement>('#custom-global-type')!;
            const name = nameInput.value.trim();
            if (!name) return;
            const type = typeSelect.value;
            this.globalOverrides.set(name, {
                name,
                type,
                value: defaultValueForType(type),
                enabled: true,
                custom: true,
            });
            nameInput.value = '';
            this.renderGlobals();
            this.emitGlobals();
        });

        // Add macro button
        modalEl.querySelector('#btn-add-macro')?.addEventListener('click', () => {
            this.macros.push({
                id: `macro-${Date.now()}-${this.nextMacroId++}`,
                name: '',
                body: '',
                enabled: true,
            });
            this.renderMacros();
            const inputs = this.macrosContainer.querySelectorAll<HTMLInputElement>('.macro-name-input');
            inputs[inputs.length - 1]?.focus();
        });

        this.populateCustomGlobalTypes();
        this.syncOptionsInputs();
        this.renderGlobals();
        this.renderMacros();
        this.updateBadge();
    }

    setAvailableVersions(versions: string[]): void {
        if (versions.length === 0) return;
        this.availableVersions = [...versions].reverse(); // newest first
        this.versionSelect.innerHTML = '';
        for (const v of this.availableVersions) {
            const opt = document.createElement('option');
            opt.value = v;
            opt.textContent = v;
            this.versionSelect.appendChild(opt);
        }
        if (this.availableVersions.includes(this.settings.version)) {
            this.versionSelect.value = this.settings.version;
        } else {
            this.settings.version = this.availableVersions[0];
            this.versionSelect.value = this.settings.version;
        }
    }

    open(tab?: 'options' | 'globals' | 'macros'): void {
        if (tab) this.setTab(tab);
        this.syncCapabilities();
        this.renderGlobals();
        this.renderMacros();
        this.modalEl.classList.remove('hidden');
    }

    close(): void {
        this.modalEl.classList.add('hidden');
    }

    setTab(tab: 'options' | 'globals' | 'macros'): void {
        this.activeTab = tab;
        this.modalEl.querySelectorAll<HTMLButtonElement>('[data-settings-tab]').forEach((btn) => {
            btn.classList.toggle('active', btn.dataset.settingsTab === tab);
        });
        this.modalEl.querySelectorAll<HTMLElement>('[data-settings-pane]').forEach((pane) => {
            pane.classList.toggle('hidden', pane.dataset.settingsPane !== tab);
        });
    }

    getSettings(): CompileSettings {
        return { ...this.settings };
    }

    getActiveGlobals(): GlobalOverride[] {
        return [...this.globalOverrides.values()].filter((g) => g.enabled);
    }

    getAllGlobals(): GlobalOverride[] {
        return [...this.globalOverrides.values()];
    }

    getMacros(): MacroDefinition[] {
        return this.macros.map((m) => ({ ...m }));
    }

    updateReflected(globals: ReflectedGlobal[], functionNames: string[]): void {
        this.reflectedGlobals = globals;
        this.reflectedFunctions = functionNames;

        // Populate entry function suggestions
        this.entryFuncList.innerHTML = '';
        for (const fn of functionNames.slice(0, 100)) {
            const opt = document.createElement('option');
            opt.value = fn;
            this.entryFuncList.appendChild(opt);
        }

        // Sync reflected globals into map without clobbering user overrides
        const reflectedNames = new Set(globals.map((g) => g.name));
        for (const rg of globals) {
            const existing = this.globalOverrides.get(rg.name);
            if (!existing) {
                const initVal =
                    rg.defaultValue !== null && rg.defaultValue !== undefined
                        ? cloneValue(rg.defaultValue)
                        : defaultValueForType(rg.type);
                this.globalOverrides.set(rg.name, {
                    name: rg.name,
                    type: rg.type,
                    value: initVal,
                    enabled: false,
                    custom: false,
                });
            } else {
                existing.custom = false;
                if (existing.type !== rg.type) {
                    existing.type = rg.type;
                    existing.value =
                        rg.defaultValue !== null && rg.defaultValue !== undefined
                            ? cloneValue(rg.defaultValue)
                            : defaultValueForType(rg.type);
                }
            }
        }

        // Remove stale non-custom disabled entries no longer in the shader
        for (const [name, g] of this.globalOverrides.entries()) {
            if (!g.custom && !reflectedNames.has(name) && !g.enabled) {
                this.globalOverrides.delete(name);
            }
        }

        this.updateBadge();
        if (!this.modalEl.classList.contains('hidden') && this.activeTab === 'globals') {
            this.renderGlobals();
        }
    }

    refreshTextures(): void {
        if (!this.modalEl.classList.contains('hidden') && this.activeTab === 'globals') {
            this.renderGlobals();
        }
    }

    private populateCustomGlobalTypes(): void {
        const select = this.modalEl.querySelector<HTMLSelectElement>('#custom-global-type');
        if (!select) return;
        select.innerHTML = '';
        for (const t of SUPPORTED_GLOBAL_TYPES) {
            const opt = document.createElement('option');
            opt.value = t;
            opt.textContent = t;
            select.appendChild(opt);
        }
    }

    private syncOptionsInputs(): void {
        this.versionSelect.value = this.settings.version;
        this.funcBehaviourSelect.value = this.settings.defaultFunctionBehaviour;
        this.reduceCheck.checked = this.settings.reduceGraph;
        this.validateCheck.checked = this.settings.validateGraph;
        this.missingGlobalsCheck.checked = this.settings.errorOnMissingGlobals;
        this.unusedGlobalsCheck.checked = this.settings.errorOnUnusedGlobals;
        this.decompileHintsCheck.checked = this.settings.decompileHints;
        this.entryFuncInput.value = this.settings.entryFunction;
    }

    private syncCapabilities(): void {
        const caps = this.callbacks.getCapabilities();
        this.validateCheck.disabled = !caps.validateGraph;
        this.decompileHintsCheck.disabled = !caps.decompileHints;
        this.entryFuncInput.disabled = !caps.entryFunction;
        this.globalsCapNotice.classList.toggle('hidden', caps.globals);
        this.macrosCapNotice.classList.toggle('hidden', caps.macros);
    }

    private updateBadge(): void {
        if (!this.badgeEl) return;
        let count = 0;
        if (this.settings.version !== DEFAULT_COMPILE_SETTINGS.version) count++;
        if (this.settings.defaultFunctionBehaviour !== DEFAULT_COMPILE_SETTINGS.defaultFunctionBehaviour) count++;
        if (this.settings.reduceGraph !== DEFAULT_COMPILE_SETTINGS.reduceGraph) count++;
        if (this.settings.validateGraph !== DEFAULT_COMPILE_SETTINGS.validateGraph) count++;
        if (this.settings.decompileHints !== DEFAULT_COMPILE_SETTINGS.decompileHints) count++;
        if (this.settings.errorOnMissingGlobals !== DEFAULT_COMPILE_SETTINGS.errorOnMissingGlobals) count++;
        if (this.settings.errorOnUnusedGlobals !== DEFAULT_COMPILE_SETTINGS.errorOnUnusedGlobals) count++;
        if (this.settings.entryFunction.trim()) count++;
        count += [...this.globalOverrides.values()].filter((g) => g.enabled).length;
        count += this.macros.filter((m) => m.enabled && m.name.trim()).length;

        this.badgeEl.textContent = String(count);
        this.badgeEl.classList.toggle('hidden', count === 0);
    }

    private emitGlobals(): void {
        this.updateBadge();
        this.callbacks.onGlobalsChange(this.getAllGlobals());
    }

    private emitMacros(): void {
        this.updateBadge();
        this.callbacks.onMacrosChange(this.getMacros());
    }

    private renderGlobals(): void {
        this.globalsContainer.innerHTML = '';
        const reflectedMap = new Map(this.reflectedGlobals.map((g) => [g.name, g]));
        const items = [...this.globalOverrides.values()];

        if (items.length === 0) {
            const empty = document.createElement('div');
            empty.className = 'empty-hint';
            empty.textContent =
                'No global variables detected in the current shader. Declare `global float scale = 1.0;` in SLX, or add a custom global below.';
            this.globalsContainer.appendChild(empty);
            return;
        }

        for (const item of items) {
            const reflected = reflectedMap.get(item.name);
            const row = document.createElement('div');
            row.className = 'global-row' + (item.enabled ? ' enabled' : '');

            const header = document.createElement('div');
            header.className = 'global-row-header';

            const toggle = document.createElement('input');
            toggle.type = 'checkbox';
            toggle.checked = item.enabled;
            toggle.title = 'Override this global during compilation';
            toggle.addEventListener('change', () => {
                item.enabled = toggle.checked;
                row.classList.toggle('enabled', item.enabled);
                this.emitGlobals();
            });

            const nameSpan = document.createElement('span');
            nameSpan.className = 'global-name mono';
            nameSpan.textContent = item.name;

            const typeBadge = document.createElement('span');
            typeBadge.className = 'pill pill-type mono';
            typeBadge.textContent = item.type;

            header.append(toggle, nameSpan, typeBadge);

            if (!reflected && !item.custom) {
                const staleTag = document.createElement('span');
                staleTag.className = 'pill pill-warn';
                staleTag.textContent = 'unused';
                header.appendChild(staleTag);
            } else if (reflected && reflected.defaultValue === null && !item.enabled) {
                const reqTag = document.createElement('span');
                reqTag.className = 'pill pill-warn';
                reqTag.textContent = 'no comptime default';
                header.appendChild(reqTag);
            }

            const rightActions = document.createElement('div');
            rightActions.className = 'global-row-actions';

            if (reflected && reflected.defaultValue !== null && reflected.defaultValue !== undefined) {
                const resetBtn = document.createElement('button');
                resetBtn.className = 'btn btn-ghost btn-xs';
                resetBtn.textContent = 'Reset';
                resetBtn.title = 'Reset to shader default value';
                resetBtn.addEventListener('click', () => {
                    item.value = cloneValue(reflected.defaultValue);
                    this.renderGlobals();
                    if (item.enabled) this.emitGlobals();
                });
                rightActions.appendChild(resetBtn);
            }

            if (item.custom || !reflected) {
                const delBtn = document.createElement('button');
                delBtn.className = 'btn btn-ghost btn-xs btn-danger-text';
                delBtn.textContent = 'Remove';
                delBtn.addEventListener('click', () => {
                    this.globalOverrides.delete(item.name);
                    this.renderGlobals();
                    this.emitGlobals();
                });
                rightActions.appendChild(delBtn);
            }

            header.appendChild(rightActions);

            const editorWrap = document.createElement('div');
            editorWrap.className = 'global-value-editor';
            editorWrap.appendChild(
                this.buildGlobalValueControl(item, () => {
                    if (!item.enabled) {
                        item.enabled = true;
                        toggle.checked = true;
                        row.classList.add('enabled');
                    }
                    this.emitGlobals();
                }),
            );

            row.append(header, editorWrap);
            this.globalsContainer.appendChild(row);
        }
    }

    private buildGlobalValueControl(item: GlobalOverride, onEdited: () => void): HTMLElement {
        const type = item.type;

        if (type === 'boolean' || type === 'bool') {
            const label = document.createElement('label');
            label.className = 'checkbox-inline';
            const cb = document.createElement('input');
            cb.type = 'checkbox';
            cb.checked = Boolean(item.value);
            cb.addEventListener('change', () => {
                item.value = cb.checked;
                onEdited();
            });
            const text = document.createElement('span');
            text.textContent = cb.checked ? 'true' : 'false';
            cb.addEventListener('change', () => {
                text.textContent = cb.checked ? 'true' : 'false';
            });
            label.append(cb, text);
            return label;
        }

        if (type === 'integer' || type === 'int' || type === 'float') {
            const input = document.createElement('input');
            input.type = 'number';
            input.className = 'input-text input-num';
            input.step = type === 'float' ? '0.05' : '1';
            input.value = String(typeof item.value === 'number' ? item.value : 0);
            input.addEventListener('input', () => {
                const n = Number(input.value);
                if (!Number.isFinite(n)) return;
                item.value = type === 'float' ? n : Math.trunc(n);
                onEdited();
            });
            return input;
        }

        if (type === 'color3' || type === 'color4') {
            const channels = type === 'color4' ? 4 : 3;
            const arr = Array.isArray(item.value) ? [...(item.value as number[])] : Array(channels).fill(1);
            while (arr.length < channels) arr.push(1);
            item.value = arr.slice(0, channels);

            const wrap = document.createElement('div');
            wrap.className = 'color-control';

            const picker = document.createElement('input');
            picker.type = 'color';
            picker.className = 'color-swatch';
            picker.value = rgbToHex(arr);

            const numInputs: HTMLInputElement[] = [];
            const labels = ['R', 'G', 'B', 'A'];
            for (let i = 0; i < channels; i++) {
                const cell = document.createElement('label');
                cell.className = 'vec-cell';
                const lbl = document.createElement('span');
                lbl.textContent = labels[i];
                const inp = document.createElement('input');
                inp.type = 'number';
                inp.step = '0.01';
                inp.className = 'input-text input-num-sm';
                inp.value = String(arr[i] ?? 0);
                inp.addEventListener('input', () => {
                    const n = Number(inp.value);
                    if (!Number.isFinite(n)) return;
                    (item.value as number[])[i] = n;
                    if (i < 3) picker.value = rgbToHex(item.value as number[]);
                    onEdited();
                });
                numInputs.push(inp);
                cell.append(lbl, inp);
                wrap.appendChild(cell);
            }

            picker.addEventListener('input', () => {
                const [r, g, b] = hexToRgb(picker.value);
                const cur = item.value as number[];
                cur[0] = r;
                cur[1] = g;
                cur[2] = b;
                numInputs[0].value = String(r);
                numInputs[1].value = String(g);
                numInputs[2].value = String(b);
                onEdited();
            });

            wrap.prepend(picker);
            return wrap;
        }

        if (type === 'vector2' || type === 'vec2' || type === 'vector3' || type === 'vec3' || type === 'vector4' || type === 'vec4') {
            const dim = type.endsWith('2') ? 2 : type.endsWith('3') ? 3 : 4;
            const arr = Array.isArray(item.value) ? [...(item.value as number[])] : Array(dim).fill(0);
            while (arr.length < dim) arr.push(0);
            item.value = arr.slice(0, dim);

            const wrap = document.createElement('div');
            wrap.className = 'vec-control';
            const axes = ['X', 'Y', 'Z', 'W'];
            for (let i = 0; i < dim; i++) {
                const cell = document.createElement('label');
                cell.className = 'vec-cell';
                const lbl = document.createElement('span');
                lbl.textContent = axes[i];
                const inp = document.createElement('input');
                inp.type = 'number';
                inp.step = '0.05';
                inp.className = 'input-text input-num-sm';
                inp.value = String(arr[i] ?? 0);
                inp.addEventListener('input', () => {
                    const n = Number(inp.value);
                    if (!Number.isFinite(n)) return;
                    (item.value as number[])[i] = n;
                    onEdited();
                });
                cell.append(lbl, inp);
                wrap.appendChild(cell);
            }
            return wrap;
        }

        if (type === 'matrix33' || type === 'mat3' || type === 'matrix44' || type === 'mat4') {
            const dim = type.includes('4') ? 4 : 3;
            const mat: number[][] = Array.isArray(item.value)
                ? (item.value as number[][]).map((r) => (Array.isArray(r) ? [...r] : Array(dim).fill(0)))
                : (defaultValueForType(type) as number[][]);
            while (mat.length < dim) mat.push(Array(dim).fill(0));
            for (const row of mat) {
                while (row.length < dim) row.push(0);
            }
            item.value = mat;

            const grid = document.createElement('div');
            grid.className = `matrix-grid matrix-${dim}`;
            for (let r = 0; r < dim; r++) {
                for (let c = 0; c < dim; c++) {
                    const inp = document.createElement('input');
                    inp.type = 'number';
                    inp.step = '0.1';
                    inp.className = 'input-text input-num-xs';
                    inp.value = String(mat[r][c] ?? 0);
                    inp.addEventListener('input', () => {
                        const n = Number(inp.value);
                        if (!Number.isFinite(n)) return;
                        mat[r][c] = n;
                        onEdited();
                    });
                    grid.appendChild(inp);
                }
            }
            return grid;
        }

        if (type === 'filename') {
            const wrap = document.createElement('div');
            wrap.className = 'filename-control';
            const input = document.createElement('input');
            input.type = 'text';
            input.className = 'input-text';
            input.placeholder = 'e.g. albedo.png';
            input.value = typeof item.value === 'string' ? item.value : '';
            input.addEventListener('input', () => {
                item.value = input.value;
                onEdited();
            });
            wrap.appendChild(input);

            const texPaths = this.callbacks.getTexturePaths();
            if (texPaths.length > 0) {
                const pick = document.createElement('select');
                pick.className = 'input-select';
                const blank = document.createElement('option');
                blank.value = '';
                blank.textContent = 'Pick uploaded texture...';
                pick.appendChild(blank);
                for (const p of texPaths) {
                    const opt = document.createElement('option');
                    opt.value = p;
                    opt.textContent = p;
                    if (p === input.value) opt.selected = true;
                    pick.appendChild(opt);
                }
                pick.addEventListener('change', () => {
                    if (!pick.value) return;
                    input.value = pick.value;
                    item.value = pick.value;
                    onEdited();
                });
                wrap.appendChild(pick);
            }
            return wrap;
        }

        // String or fallback JSON editor
        const input = document.createElement('input');
        input.type = 'text';
        input.className = 'input-text';
        input.value = typeof item.value === 'string' ? item.value : JSON.stringify(item.value ?? '');
        input.addEventListener('input', () => {
            if (type === 'string') {
                item.value = input.value;
                onEdited();
            } else {
                try {
                    item.value = JSON.parse(input.value);
                    onEdited();
                } catch {
                    // Wait for valid JSON
                }
            }
        });
        return input;
    }

    private renderMacros(): void {
        this.macrosContainer.innerHTML = '';
        if (this.macros.length === 0) {
            const empty = document.createElement('div');
            empty.className = 'empty-hint';
            empty.textContent =
                'No preprocessor macros defined. Add flag macros (for #ifdef) or value macros (e.g. ITERATIONS = 8).';
            this.macrosContainer.appendChild(empty);
            return;
        }

        for (const macro of this.macros) {
            const row = document.createElement('div');
            row.className = 'macro-row';

            const toggle = document.createElement('input');
            toggle.type = 'checkbox';
            toggle.checked = macro.enabled;
            toggle.addEventListener('change', () => {
                macro.enabled = toggle.checked;
                this.emitMacros();
            });

            const nameInput = document.createElement('input');
            nameInput.type = 'text';
            nameInput.className = 'input-text mono macro-name-input';
            nameInput.placeholder = 'MACRO_NAME';
            nameInput.value = macro.name;
            nameInput.addEventListener('change', () => {
                macro.name = nameInput.value.trim();
                this.emitMacros();
            });

            const eq = document.createElement('span');
            eq.className = 'macro-eq';
            eq.textContent = '=';

            const bodyInput = document.createElement('input');
            bodyInput.type = 'text';
            bodyInput.className = 'input-text mono macro-body-input';
            bodyInput.placeholder = '(optional value, empty = flag)';
            bodyInput.value = macro.body;
            bodyInput.addEventListener('change', () => {
                macro.body = bodyInput.value;
                this.emitMacros();
            });

            const delBtn = document.createElement('button');
            delBtn.className = 'btn btn-ghost btn-xs btn-danger-text';
            delBtn.textContent = '×';
            delBtn.title = 'Delete macro';
            delBtn.addEventListener('click', () => {
                this.macros = this.macros.filter((m) => m.id !== macro.id);
                this.renderMacros();
                this.emitMacros();
            });

            row.append(toggle, nameInput, eq, bodyInput, delBtn);
            this.macrosContainer.appendChild(row);
        }
    }
}
