import { marked } from 'marked';
import { describeInput, formatDefaultValue } from '@slx-lang/signatures';
import type { BrowserSlxLanguage, NodeSignature } from '../editor/slxLanguage';
import type { DocEntry } from '../types';

export interface DocsDrawerCallbacks {
    getVersion: () => string;
    onTryCode: (code: string) => void;
    onInsertSnippet: (snippet: string) => void;
}

function escapeHtml(text: string): string {
    return text
        .replace(/&/g, '&amp;')
        .replace(/</g, '&lt;')
        .replace(/>/g, '&gt;')
        .replace(/"/g, '&quot;');
}

function buildNodeCallSnippet(name: string, sig: NodeSignature): string {
    const ret = sig.outputs.length === 1 ? sig.outputs[0].type : '';
    const args = sig.inputs
        .slice(0, 4)
        .map((inp) => {
            const def = formatDefaultValue(inp);
            return `${inp.name} = ${def ?? inp.name}`;
        })
        .join(', ');
    if (ret && sig.inputs.length <= 4) {
        return `${name}(${args})`;
    }
    return `${name}()`;
}

export class DocsDrawer {
    private activeTab: 'slx' | 'mtlx' = 'slx';
    private docs: DocEntry[] = [];
    private activeDocId = '';
    private selectedNode = '';
    private nodeSearch = '';
    private nodeGroup = 'all';

    private slxListEl: HTMLElement;
    private slxContentEl: HTMLElement;
    private slxSearchInput: HTMLInputElement;
    private mtlxSearchInput: HTMLInputElement;
    private mtlxGroupSelect: HTMLSelectElement;
    private mtlxListEl: HTMLElement;
    private mtlxDetailEl: HTMLElement;

    constructor(
        private readonly drawerEl: HTMLElement,
        private readonly language: BrowserSlxLanguage,
        docs: DocEntry[],
        private readonly callbacks: DocsDrawerCallbacks,
    ) {
        this.docs = docs;
        this.activeDocId = docs[0]?.id ?? '';

        this.slxListEl = drawerEl.querySelector('#docs-slx-nav')!;
        this.slxContentEl = drawerEl.querySelector('#docs-slx-content')!;
        this.slxSearchInput = drawerEl.querySelector('#docs-slx-search')!;
        this.mtlxSearchInput = drawerEl.querySelector('#docs-mtlx-search')!;
        this.mtlxGroupSelect = drawerEl.querySelector('#docs-mtlx-group')!;
        this.mtlxListEl = drawerEl.querySelector('#docs-mtlx-list')!;
        this.mtlxDetailEl = drawerEl.querySelector('#docs-mtlx-detail')!;

        drawerEl.querySelector('#docs-close-btn')?.addEventListener('click', () => this.close());
        drawerEl.addEventListener('click', (e) => {
            if (e.target === drawerEl) this.close();
        });

        drawerEl.querySelectorAll<HTMLButtonElement>('[data-docs-tab]').forEach((btn) => {
            btn.addEventListener('click', () => {
                this.setTab(btn.dataset.docsTab as 'slx' | 'mtlx');
            });
        });

        this.slxSearchInput.addEventListener('input', () => this.renderSlxDoc());
        this.mtlxSearchInput.addEventListener('input', () => {
            this.nodeSearch = this.mtlxSearchInput.value.trim().toLowerCase();
            this.renderMtlxList();
        });
        this.mtlxGroupSelect.addEventListener('change', () => {
            this.nodeGroup = this.mtlxGroupSelect.value;
            this.renderMtlxList();
        });

        this.renderSlxNav();
        this.renderSlxDoc();
        this.refreshMaterialXVersion();
    }

    open(tab?: 'slx' | 'mtlx', nodeName?: string): void {
        if (tab) this.setTab(tab);
        if (nodeName) {
            this.selectedNode = nodeName;
            this.renderMtlxDetail();
        }
        this.drawerEl.classList.remove('hidden');
    }

    close(): void {
        this.drawerEl.classList.add('hidden');
    }

    setTab(tab: 'slx' | 'mtlx'): void {
        this.activeTab = tab;
        this.drawerEl.querySelectorAll<HTMLButtonElement>('[data-docs-tab]').forEach((btn) => {
            btn.classList.toggle('active', btn.dataset.docsTab === tab);
        });
        this.drawerEl.querySelectorAll<HTMLElement>('[data-docs-pane]').forEach((pane) => {
            pane.classList.toggle('hidden', pane.dataset.docsPane !== tab);
        });
    }

    refreshMaterialXVersion(): void {
        const version = this.callbacks.getVersion();
        const groups = this.language.nodeGroups(version);
        this.mtlxGroupSelect.innerHTML = '<option value="all">All groups</option>';
        for (const g of groups) {
            const opt = document.createElement('option');
            opt.value = g;
            opt.textContent = g;
            this.mtlxGroupSelect.appendChild(opt);
        }
        if (groups.includes(this.nodeGroup)) {
            this.mtlxGroupSelect.value = this.nodeGroup;
        } else {
            this.nodeGroup = 'all';
        }
        this.renderMtlxList();
        if (this.selectedNode) this.renderMtlxDetail();
    }

    private renderSlxNav(): void {
        this.slxListEl.innerHTML = '';
        for (const doc of this.docs) {
            const btn = document.createElement('button');
            btn.className = 'docs-nav-item' + (doc.id === this.activeDocId ? ' active' : '');
            btn.textContent = doc.title;
            btn.title = doc.description;
            btn.addEventListener('click', () => {
                this.activeDocId = doc.id;
                this.renderSlxNav();
                this.renderSlxDoc();
            });
            this.slxListEl.appendChild(btn);
        }
    }

    private renderSlxDoc(): void {
        const doc = this.docs.find((d) => d.id === this.activeDocId);
        if (!doc) {
            this.slxContentEl.innerHTML = '<div class="empty-hint">No SLX documentation loaded.</div>';
            return;
        }

        const query = this.slxSearchInput.value.trim().toLowerCase();
        const rawHtml = marked.parse(doc.markdown, { async: false }) as string;

        // Parse into a detached container to rewrite relative links/images safely and add "Try in Editor" buttons.
        const container = document.createElement('div');
        container.className = 'markdown-body';
        container.innerHTML = rawHtml;

        // Strip any inline scripts or dangerous handlers defensively
        container.querySelectorAll('script, iframe, object, embed').forEach((el) => el.remove());

        // Rewrite relative GitHub links to open on GitHub in a new tab
        const ghBase = 'https://github.com/jakethorn/ShadingLanguageX/blob/main/';
        const rawBase = 'https://raw.githubusercontent.com/jakethorn/ShadingLanguageX/main/';
        const docDir = doc.sourcePath.includes('/') ? doc.sourcePath.slice(0, doc.sourcePath.lastIndexOf('/') + 1) : '';

        container.querySelectorAll<HTMLAnchorElement>('a[href]').forEach((a) => {
            const href = a.getAttribute('href') || '';
            if (href.startsWith('#')) return;
            if (!/^https?:\/\//i.test(href)) {
                a.href = new URL(href, ghBase + docDir).href;
            }
            a.target = '_blank';
            a.rel = 'noopener noreferrer';
        });

        container.querySelectorAll<HTMLImageElement>('img[src]').forEach((img) => {
            const src = img.getAttribute('src') || '';
            if (!/^https?:\/\//i.test(src)) {
                img.src = new URL(src, rawBase + docDir).href;
            }
            img.loading = 'lazy';
        });

        // Add "Try in Editor" button to SLX / MXSL code blocks
        container.querySelectorAll('pre').forEach((pre) => {
            const codeEl = pre.querySelector('code');
            if (!codeEl) return;
            const cls = codeEl.className || '';
            const text = codeEl.textContent || '';
            if (/(language-(slx|mxsl|c|cpp|glsl)|^$)/.test(cls) && text.includes(';') && !text.trim().startsWith('<')) {
                const wrapper = document.createElement('div');
                wrapper.className = 'doc-code-wrap';
                pre.parentNode?.insertBefore(wrapper, pre);
                wrapper.appendChild(pre);

                const bar = document.createElement('div');
                bar.className = 'doc-code-actions';
                const copyBtn = document.createElement('button');
                copyBtn.className = 'btn btn-ghost btn-xs';
                copyBtn.textContent = 'Copy';
                copyBtn.addEventListener('click', () => {
                    navigator.clipboard?.writeText(text).catch(() => {});
                    copyBtn.textContent = 'Copied';
                    setTimeout(() => (copyBtn.textContent = 'Copy'), 1000);
                });

                const tryBtn = document.createElement('button');
                tryBtn.className = 'btn btn-primary btn-xs';
                tryBtn.textContent = 'Try in Editor';
                tryBtn.addEventListener('click', () => {
                    this.callbacks.onTryCode(text.trim() + '\n');
                    this.close();
                });

                bar.append(copyBtn, tryBtn);
                wrapper.appendChild(bar);
            }
        });

        this.slxContentEl.innerHTML = '';
        this.slxContentEl.appendChild(container);

        // If user typed a search term, scroll to the first matching heading or paragraph
        if (query) {
            const match = Array.from(container.querySelectorAll<HTMLElement>('h1, h2, h3, h4, p, li, code')).find((el) =>
                (el.textContent || '').toLowerCase().includes(query),
            );
            if (match) {
                match.classList.add('doc-search-hit');
                match.scrollIntoView({ behavior: 'smooth', block: 'center' });
            }
        } else {
            this.slxContentEl.scrollTop = 0;
        }
    }

    private renderMtlxList(): void {
        const version = this.callbacks.getVersion();
        const names = this.language.nodeNames(version).filter((name) => {
            if (this.nodeSearch && !name.toLowerCase().includes(this.nodeSearch)) {
                const sigs = this.language.nodeSignatures(name, version);
                const matchesGroup = sigs.some((s) => (s.group || '').toLowerCase().includes(this.nodeSearch));
                if (!matchesGroup) return false;
            }
            if (this.nodeGroup !== 'all') {
                const sigs = this.language.nodeSignatures(name, version);
                if (!sigs.some((s) => s.group === this.nodeGroup)) return false;
            }
            return true;
        });

        this.mtlxListEl.innerHTML = '';
        if (names.length === 0) {
            const empty = document.createElement('div');
            empty.className = 'empty-hint';
            empty.textContent = 'No matching MaterialX nodes.';
            this.mtlxListEl.appendChild(empty);
            return;
        }

        if (!this.selectedNode || !names.includes(this.selectedNode)) {
            this.selectedNode = names.includes('standard_surface') ? 'standard_surface' : names[0];
            this.renderMtlxDetail();
        }

        for (const name of names) {
            const sigs = this.language.nodeSignatures(name, version);
            const group = sigs.find((s) => s.group)?.group || '';
            const btn = document.createElement('button');
            btn.className = 'docs-node-item' + (name === this.selectedNode ? ' active' : '');

            const title = document.createElement('span');
            title.className = 'mono';
            title.textContent = name;

            const tag = document.createElement('span');
            tag.className = 'docs-node-group';
            tag.textContent = group;

            btn.append(title, tag);
            btn.addEventListener('click', () => {
                this.selectedNode = name;
                this.renderMtlxList();
                this.renderMtlxDetail();
            });
            this.mtlxListEl.appendChild(btn);
        }
    }

    private renderMtlxDetail(): void {
        const version = this.callbacks.getVersion();
        const name = this.selectedNode;
        if (!name) {
            this.mtlxDetailEl.innerHTML = '<div class="empty-hint">Select a MaterialX node to inspect its signatures.</div>';
            return;
        }

        const sigs = this.language.nodeSignatures(name, version);
        const group = sigs.find((s) => s.group)?.group || 'standard';
        const specUrl = this.language.specLink(name);
        const pgUrl = this.language.playgroundDocLink(name);

        const wrap = document.createElement('div');
        wrap.className = 'mtlx-node-detail';

        // Header
        const header = document.createElement('div');
        header.className = 'mtlx-detail-header';
        header.innerHTML = `
            <div>
                <h3 class="mono">${escapeHtml(name)}</h3>
                <div class="mtlx-detail-meta">MaterialX ${escapeHtml(version)} · ${escapeHtml(group)} · ${sigs.length} signature${sigs.length === 1 ? '' : 's'}</div>
            </div>
        `;

        const linksBar = document.createElement('div');
        linksBar.className = 'mtlx-detail-links';

        const insertBtn = document.createElement('button');
        insertBtn.className = 'btn btn-primary btn-xs';
        insertBtn.textContent = 'Insert Call';
        insertBtn.addEventListener('click', () => {
            if (sigs[0]) {
                this.callbacks.onInsertSnippet(buildNodeCallSnippet(name, sigs[0]));
                this.close();
            }
        });
        linksBar.appendChild(insertBtn);

        if (specUrl) {
            const specA = document.createElement('a');
            specA.className = 'btn btn-ghost btn-xs';
            specA.href = specUrl;
            specA.target = '_blank';
            specA.rel = 'noopener noreferrer';
            specA.textContent = 'MaterialX Spec ↗';
            linksBar.appendChild(specA);
        }

        const pgA = document.createElement('a');
        pgA.className = 'btn btn-ghost btn-xs';
        pgA.href = pgUrl;
        pgA.target = '_blank';
        pgA.rel = 'noopener noreferrer';
        pgA.textContent = 'Playground Docs ↗';
        linksBar.appendChild(pgA);

        header.appendChild(linksBar);
        wrap.appendChild(header);

        // Signatures
        const sigBlock = document.createElement('div');
        sigBlock.className = 'mtlx-sig-section';
        sigBlock.innerHTML = '<h4>SLX Signatures</h4>';
        const pre = document.createElement('pre');
        pre.className = 'mono mtlx-sig-code';
        pre.textContent = sigs
            .map((s) => {
                const ret =
                    s.outputs.length === 1
                        ? s.outputs[0].type
                        : `{${s.outputs.map((o) => `${o.type} ${o.name}`).join(', ')}}`;
                const ins = s.inputs.map((i) => `${i.uniform ? 'uniform ' : ''}${i.type} ${i.name}`).join(', ');
                return `${ret} ${name}(${ins})`;
            })
            .join('\n');
        sigBlock.appendChild(pre);
        wrap.appendChild(sigBlock);

        // Inputs table (from primary / largest signature)
        const primary = [...sigs].sort((a, b) => b.inputs.length - a.inputs.length)[0];
        if (primary && primary.inputs.length > 0) {
            const tableSection = document.createElement('div');
            tableSection.className = 'mtlx-ports-section';
            tableSection.innerHTML = '<h4>Inputs</h4>';

            const table = document.createElement('table');
            table.className = 'mtlx-ports-table';
            table.innerHTML = `
                <thead>
                    <tr>
                        <th>Name</th>
                        <th>Type</th>
                        <th>Default / Details</th>
                    </tr>
                </thead>
                <tbody></tbody>
            `;
            const tbody = table.querySelector('tbody')!;
            for (const inp of primary.inputs) {
                const tr = document.createElement('tr');
                const desc = describeInput(inp);
                const defVal = formatDefaultValue(inp);
                tr.innerHTML = `
                    <td class="mono">${escapeHtml(inp.name)}</td>
                    <td class="mono"><span class="pill pill-type">${escapeHtml(inp.type)}</span></td>
                    <td>${escapeHtml(desc || defVal || '—')}</td>
                `;
                tbody.appendChild(tr);
            }
            tableSection.appendChild(table);
            wrap.appendChild(tableSection);
        }

        // Outputs table
        if (primary && primary.outputs.length > 0) {
            const outSection = document.createElement('div');
            outSection.className = 'mtlx-ports-section';
            outSection.innerHTML = '<h4>Outputs</h4>';
            const ul = document.createElement('div');
            ul.className = 'mtlx-outputs-list';
            for (const out of primary.outputs) {
                const chip = document.createElement('span');
                chip.className = 'pill pill-type mono';
                chip.textContent = `${out.type} ${out.name}`;
                ul.appendChild(chip);
            }
            outSection.appendChild(ul);
            wrap.appendChild(outSection);
        }

        this.mtlxDetailEl.innerHTML = '';
        this.mtlxDetailEl.appendChild(wrap);
    }
}
