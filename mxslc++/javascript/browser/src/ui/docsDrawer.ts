import { marked } from 'marked';
import { describeInput, formatDefaultValue } from '@slx-lang/signatures';
import type { BrowserSlxLanguage, NodeSignature } from '../editor/slxLanguage';
import type { DocEntry } from '../types';

export interface DocsDrawerCallbacks {
    getVersion: () => string;
    onTryCode: (code: string) => void;
    onInsertSnippet: (snippet: string) => void;
    onShowTab: (tab: 'slx' | 'mtlx') => void;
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

const GROUP_LABELS: Record<string, string> = {
    colortransform: 'Color Transform',
    convolution2d: 'Convolution 2D',
    npr: 'NPR',
    pbr: 'PBR',
    procedural2d: 'Procedural 2D',
    procedural3d: 'Procedural 3D',
    texture2d: 'Texture 2D',
    texture3d: 'Texture 3D',
};

function formatGroupLabel(group: string): string {
    if (GROUP_LABELS[group]) return GROUP_LABELS[group];
    return group ? group.charAt(0).toUpperCase() + group.slice(1) : 'Other';
}

export class DocsDrawer {
    private docs: DocEntry[] = [];
    private activeDocId = '';
    private selectedNode = '';
    private nodeSearch = '';
    private expandedGroups = new Set<string>();

    private slxListEl: HTMLElement;
    private slxContentEl: HTMLElement;
    private slxSearchInput: HTMLInputElement;
    private mtlxSearchInput: HTMLInputElement;
    private mtlxListEl: HTMLElement;
    private mtlxDetailEl: HTMLElement;

    constructor(
        rootEl: HTMLElement,
        private readonly language: BrowserSlxLanguage,
        docs: DocEntry[],
        private readonly callbacks: DocsDrawerCallbacks,
    ) {
        this.docs = docs;
        this.activeDocId = docs[0]?.id ?? '';

        this.slxListEl = rootEl.querySelector('#docs-slx-nav')!;
        this.slxContentEl = rootEl.querySelector('#docs-slx-content')!;
        this.slxSearchInput = rootEl.querySelector('#docs-slx-search')!;
        this.mtlxSearchInput = rootEl.querySelector('#docs-mtlx-search')!;
        this.mtlxListEl = rootEl.querySelector('#docs-mtlx-list')!;
        this.mtlxDetailEl = rootEl.querySelector('#docs-mtlx-detail')!;

        this.slxSearchInput.addEventListener('input', () => this.renderSlxDoc());
        this.mtlxSearchInput.addEventListener('input', () => {
            this.nodeSearch = this.mtlxSearchInput.value.trim().toLowerCase();
            this.renderMtlxList();
        });

        this.renderSlxNav();
        this.renderSlxDoc();
        this.refreshMaterialXVersion();
    }

    open(tab: 'slx' | 'mtlx' = 'slx', nodeName?: string): void {
        if (nodeName) {
            this.selectedNode = nodeName;
            const version = this.callbacks.getVersion();
            const group = this.language.nodeSignatures(nodeName, version).find((s) => s.group)?.group || 'other';
            this.expandedGroups.add(group);
            this.renderMtlxList();
            this.renderMtlxDetail();
        }
        this.callbacks.onShowTab(tab);
    }

    refreshMaterialXVersion(): void {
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
            if (!this.nodeSearch) return true;
            if (name.toLowerCase().includes(this.nodeSearch)) return true;
            const sigs = this.language.nodeSignatures(name, version);
            return sigs.some((s) => {
                const group = s.group || '';
                return (
                    group.toLowerCase().includes(this.nodeSearch) ||
                    formatGroupLabel(group).toLowerCase().includes(this.nodeSearch)
                );
            });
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

        const grouped = new Map<string, string[]>();
        for (const name of names) {
            const sigs = this.language.nodeSignatures(name, version);
            const group = sigs.find((s) => s.group)?.group || 'other';
            const list = grouped.get(group);
            if (list) {
                list.push(name);
            } else {
                grouped.set(group, [name]);
            }
        }

        const sortedGroups = [...grouped.keys()].sort((a, b) =>
            formatGroupLabel(a).localeCompare(formatGroupLabel(b)),
        );
        const searching = this.nodeSearch.length > 0;

        for (const group of sortedGroups) {
            const groupNodes = grouped.get(group)!;
            const isExpanded = searching || this.expandedGroups.has(group);

            const section = document.createElement('div');
            section.className = 'docs-group' + (isExpanded ? ' expanded' : '');

            const headerBtn = document.createElement('button');
            headerBtn.type = 'button';
            headerBtn.className = 'docs-group-header';
            headerBtn.setAttribute('aria-expanded', String(isExpanded));

            const chevron = document.createElement('span');
            chevron.className = `codicon ${isExpanded ? 'codicon-chevron-down' : 'codicon-chevron-right'} docs-group-chevron`;
            chevron.setAttribute('aria-hidden', 'true');

            const label = document.createElement('span');
            label.className = 'docs-group-title';
            label.textContent = formatGroupLabel(group);

            const count = document.createElement('span');
            count.className = 'docs-group-count';
            count.textContent = String(groupNodes.length);

            headerBtn.append(chevron, label, count);
            headerBtn.addEventListener('click', () => {
                if (this.expandedGroups.has(group)) {
                    this.expandedGroups.delete(group);
                } else {
                    this.expandedGroups.add(group);
                }
                this.renderMtlxList();
            });
            section.appendChild(headerBtn);

            if (isExpanded) {
                const itemsWrap = document.createElement('div');
                itemsWrap.className = 'docs-group-items';
                for (const name of groupNodes) {
                    const btn = document.createElement('button');
                    btn.type = 'button';
                    btn.className = 'docs-node-item' + (name === this.selectedNode ? ' active' : '');
                    btn.textContent = name;
                    btn.addEventListener('click', () => {
                        this.selectedNode = name;
                        this.renderMtlxList();
                        this.renderMtlxDetail();
                    });
                    itemsWrap.appendChild(btn);
                }
                section.appendChild(itemsWrap);
            }

            this.mtlxListEl.appendChild(section);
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
            }
        });
        linksBar.appendChild(insertBtn);

        if (specUrl) {
            const specA = document.createElement('a');
            specA.className = 'btn btn-ghost btn-xs';
            specA.href = specUrl;
            specA.target = '_blank';
            specA.rel = 'noopener noreferrer';
            specA.textContent = 'MaterialX specification ↗';
            linksBar.appendChild(specA);
        }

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
