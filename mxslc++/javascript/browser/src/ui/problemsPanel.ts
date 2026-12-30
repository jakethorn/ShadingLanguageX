import type { LogEntry, ProblemEntry } from '../types';

export class ProblemsPanel {
    private activeTab: 'problems' | 'log' = 'problems';
    private collapsed = false;
    private compilerProblems: ProblemEntry[] = [];
    private viewerProblems: ProblemEntry[] = [];
    private logs: LogEntry[] = [];

    private panelEl: HTMLElement;
    private problemsListEl: HTMLElement;
    private logListEl: HTMLElement;
    private problemCountEl: HTMLElement;
    private tabProblemsBtn: HTMLElement;
    private tabLogBtn: HTMLElement;
    private collapseBtn: HTMLElement;

    constructor(
        panelEl: HTMLElement,
        private readonly onJumpToLine: (line: number) => void,
    ) {
        this.panelEl = panelEl;
        this.problemsListEl = panelEl.querySelector('#problems-list')!;
        this.logListEl = panelEl.querySelector('#log-list')!;
        this.problemCountEl = panelEl.querySelector('#problems-count')!;
        this.tabProblemsBtn = panelEl.querySelector('#tab-problems')!;
        this.tabLogBtn = panelEl.querySelector('#tab-log')!;
        this.collapseBtn = panelEl.querySelector('#bottom-collapse-btn')!;

        this.tabProblemsBtn.addEventListener('click', () => {
            this.setCollapsed(false);
            this.setTab('problems');
        });
        this.tabLogBtn.addEventListener('click', () => {
            this.setCollapsed(false);
            this.setTab('log');
        });
        this.collapseBtn.addEventListener('click', () => this.setCollapsed(!this.collapsed));
        panelEl.querySelector('#clear-log-btn')?.addEventListener('click', () => {
            this.logs = [];
            this.renderLogs();
        });

        this.renderProblems();
        this.renderLogs();
    }

    setTab(tab: 'problems' | 'log'): void {
        this.activeTab = tab;
        this.tabProblemsBtn.classList.toggle('active', tab === 'problems');
        this.tabLogBtn.classList.toggle('active', tab === 'log');
        this.problemsListEl.classList.toggle('hidden', tab !== 'problems');
        this.logListEl.classList.toggle('hidden', tab !== 'log');
    }

    setCollapsed(collapsed: boolean): void {
        this.collapsed = collapsed;
        this.panelEl.classList.toggle('collapsed', collapsed);
        this.collapseBtn.textContent = collapsed ? '▲' : '▼';
        this.collapseBtn.title = collapsed ? 'Expand panel' : 'Collapse panel';
    }

    setCompilerProblems(problems: ProblemEntry[]): void {
        this.compilerProblems = problems;
        this.renderProblems();
    }

    setViewerProblems(problems: ProblemEntry[]): void {
        this.viewerProblems = problems;
        this.renderProblems();
    }

    addViewerProblem(message: string): void {
        this.viewerProblems = [
            ...this.viewerProblems.slice(-9),
            {
                source: 'viewer',
                severity: 'warning',
                category: '3D Viewer',
                message,
            },
        ];
        this.renderProblems();
    }

    clearViewerProblems(): void {
        if (this.viewerProblems.length === 0) return;
        this.viewerProblems = [];
        this.renderProblems();
    }

    log(level: LogEntry['level'], message: string): void {
        const timestamp = new Date().toLocaleTimeString();
        this.logs.push({ timestamp, level, message });
        if (this.logs.length > 250) this.logs.shift();
        this.renderLogs();
    }

    private renderProblems(): void {
        const all = [...this.compilerProblems, ...this.viewerProblems];
        this.problemCountEl.textContent = String(all.length);
        this.problemCountEl.classList.toggle('has-errors', this.compilerProblems.length > 0);
        this.problemCountEl.classList.toggle(
            'has-warnings',
            this.compilerProblems.length === 0 && this.viewerProblems.length > 0,
        );

        this.problemsListEl.innerHTML = '';
        if (all.length === 0) {
            const ok = document.createElement('div');
            ok.className = 'empty-hint';
            ok.textContent = 'No problems detected.';
            this.problemsListEl.appendChild(ok);
            return;
        }

        for (const p of all) {
            const row = document.createElement('div');
            row.className = `problem-row severity-${p.severity}` + (p.line ? ' clickable' : '');

            const badge = document.createElement('span');
            badge.className = `problem-badge ${p.severity}`;
            badge.textContent = p.category;

            const msg = document.createElement('span');
            msg.className = 'problem-message';
            msg.textContent = p.message;

            row.append(badge, msg);

            if (p.line !== undefined) {
                const loc = document.createElement('span');
                loc.className = 'problem-location';
                loc.textContent = p.file ? `${p.file}:${p.line}` : `Ln ${p.line}`;
                row.appendChild(loc);
                row.addEventListener('click', () => this.onJumpToLine(p.line!));
            }

            this.problemsListEl.appendChild(row);
        }
    }

    private renderLogs(): void {
        this.logListEl.innerHTML = '';
        if (this.logs.length === 0) {
            const empty = document.createElement('div');
            empty.className = 'empty-hint';
            empty.textContent = 'No log messages yet.';
            this.logListEl.appendChild(empty);
            return;
        }
        for (const entry of this.logs) {
            const row = document.createElement('div');
            row.className = `log-row log-${entry.level}`;

            const time = document.createElement('span');
            time.className = 'log-time';
            time.textContent = `[${entry.timestamp}]`;

            const text = document.createElement('span');
            text.className = 'log-text';
            text.textContent = entry.message;

            row.append(time, text);
            this.logListEl.appendChild(row);
        }
        this.logListEl.scrollTop = this.logListEl.scrollHeight;
    }
}
