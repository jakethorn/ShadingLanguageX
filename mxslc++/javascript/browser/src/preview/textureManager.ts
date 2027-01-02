import type { TextureAsset } from '../types';

export interface TextureManagerCallbacks {
    onChange: (textures: TextureAsset[]) => void;
    onInsertSnippet: (snippet: string) => void;
    onLog: (level: 'info' | 'success' | 'warning' | 'error', msg: string) => void;
}

function formatBytes(bytes: number): string {
    if (bytes < 1024) return `${bytes} B`;
    if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
    return `${(bytes / (1024 * 1024)).toFixed(2)} MB`;
}

export class TextureManager {
    private textures: TextureAsset[] = [];
    private nextId = 1;
    private revision = 0;
    private modalEl: HTMLElement;
    private listEl: HTMLElement;
    private fileInput: HTMLInputElement;
    private badgeEl: HTMLElement | null;

    constructor(
        modalEl: HTMLElement,
        badgeEl: HTMLElement | null,
        private readonly callbacks: TextureManagerCallbacks,
    ) {
        this.modalEl = modalEl;
        this.badgeEl = badgeEl;
        this.listEl = modalEl.querySelector('#textures-list')!;
        this.fileInput = modalEl.querySelector('#texture-file-input')!;

        modalEl.querySelector('#textures-close-btn')?.addEventListener('click', () => this.close());
        modalEl.querySelector('#textures-add-btn')?.addEventListener('click', () => this.fileInput.click());
        modalEl.querySelector('#textures-clear-btn')?.addEventListener('click', () => this.clearAll());
        modalEl.addEventListener('click', (e) => {
            if (e.target === modalEl) this.close();
        });

        this.fileInput.addEventListener('change', () => {
            if (this.fileInput.files && this.fileInput.files.length > 0) {
                this.addFiles(this.fileInput.files);
                this.fileInput.value = '';
            }
        });

        const dropzone = modalEl.querySelector('#textures-dropzone');
        if (dropzone) {
            dropzone.addEventListener('dragover', (e) => {
                e.preventDefault();
                dropzone.classList.add('drag-over');
            });
            dropzone.addEventListener('dragleave', () => dropzone.classList.remove('drag-over'));
            dropzone.addEventListener('drop', (e) => {
                e.preventDefault();
                dropzone.classList.remove('drag-over');
                const dt = (e as DragEvent).dataTransfer;
                if (dt?.files && dt.files.length > 0) {
                    this.addFiles(dt.files);
                }
            });
        }

        this.render();
    }

    open(): void {
        this.modalEl.classList.remove('hidden');
        this.render();
    }

    close(): void {
        this.modalEl.classList.add('hidden');
    }

    getAll(): TextureAsset[] {
        return [...this.textures];
    }

    getPaths(): string[] {
        return this.textures.map((t) => t.path);
    }

    getRevision(): number {
        return this.revision;
    }

    toBlobMap(): Record<string, Blob> {
        const map: Record<string, Blob> = {};
        for (const t of this.textures) {
            const key = t.path.trim();
            if (key) map[key] = t.blob;
        }
        return map;
    }

    addFiles(files: FileList | File[]): void {
        let added = 0;
        for (const file of Array.from(files)) {
            const existing = this.textures.find((t) => t.path === file.name);
            if (existing) {
                URL.revokeObjectURL(existing.url);
                existing.blob = file;
                existing.url = URL.createObjectURL(file);
                existing.size = file.size;
            } else {
                this.textures.push({
                    id: `tex-${this.nextId++}`,
                    path: file.name,
                    blob: file,
                    url: URL.createObjectURL(file),
                    size: file.size,
                });
            }
            added++;
        }
        if (added > 0) {
            this.revision++;
            this.callbacks.onLog('success', `Loaded ${added} local texture${added > 1 ? 's' : ''}.`);
            this.render();
            this.callbacks.onChange(this.getAll());
        }
    }

    private remove(id: string): void {
        const idx = this.textures.findIndex((t) => t.id === id);
        if (idx === -1) return;
        URL.revokeObjectURL(this.textures[idx].url);
        this.textures.splice(idx, 1);
        this.revision++;
        this.render();
        this.callbacks.onChange(this.getAll());
    }

    private clearAll(): void {
        for (const t of this.textures) URL.revokeObjectURL(t.url);
        this.textures = [];
        this.revision++;
        this.render();
        this.callbacks.onChange([]);
    }

    private render(): void {
        if (this.badgeEl) {
            this.badgeEl.textContent = String(this.textures.length);
            this.badgeEl.classList.toggle('hidden', this.textures.length === 0);
        }

        this.listEl.innerHTML = '';
        if (this.textures.length === 0) {
            const empty = document.createElement('div');
            empty.className = 'empty-hint';
            empty.textContent =
                'No local textures uploaded yet. Upload images (PNG, JPEG, WebP, EXR, HDR, TIF) and reference their path in image<color3>("filename.png").';
            this.listEl.appendChild(empty);
            return;
        }

        for (const tex of this.textures) {
            const row = document.createElement('div');
            row.className = 'texture-row';

            const thumb = document.createElement('img');
            thumb.className = 'texture-thumb';
            thumb.src = tex.url;
            thumb.alt = tex.path;
            thumb.onerror = () => {
                thumb.style.display = 'none';
            };

            const info = document.createElement('div');
            info.className = 'texture-info';

            const pathInput = document.createElement('input');
            pathInput.type = 'text';
            pathInput.className = 'input-text texture-path-input';
            pathInput.value = tex.path;
            pathInput.title = 'Relative path referenced in SLX image(...) calls';
            pathInput.addEventListener('change', () => {
                tex.path = pathInput.value.trim() || tex.path;
                this.revision++;
                this.callbacks.onChange(this.getAll());
            });

            const meta = document.createElement('div');
            meta.className = 'texture-meta';
            meta.textContent = formatBytes(tex.size);

            info.append(pathInput, meta);

            const actions = document.createElement('div');
            actions.className = 'texture-actions';

            const insertBtn = document.createElement('button');
            insertBtn.className = 'btn btn-ghost btn-xs';
            insertBtn.textContent = 'Insert';
            insertBtn.title = 'Insert image<color3>(...) call at cursor';
            insertBtn.addEventListener('click', () => {
                this.callbacks.onInsertSnippet(`image<color3>(${JSON.stringify(tex.path)})`);
                this.close();
            });

            const copyBtn = document.createElement('button');
            copyBtn.className = 'btn btn-ghost btn-xs';
            copyBtn.textContent = 'Copy';
            copyBtn.title = 'Copy texture path';
            copyBtn.addEventListener('click', () => {
                navigator.clipboard?.writeText(tex.path).catch(() => {});
                copyBtn.textContent = 'Copied';
                setTimeout(() => {
                    copyBtn.textContent = 'Copy';
                }, 1200);
            });

            const delBtn = document.createElement('button');
            delBtn.className = 'btn btn-ghost btn-xs btn-danger-text';
            delBtn.textContent = 'Remove';
            delBtn.addEventListener('click', () => this.remove(tex.id));

            actions.append(insertBtn, copyBtn, delBtn);
            row.append(thumb, info, actions);
            this.listEl.appendChild(row);
        }
    }
}
