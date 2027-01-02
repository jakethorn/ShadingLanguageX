export function initHorizontalSplitter(
    splitterEl: HTMLElement,
    leftPane: HTMLElement,
    containerEl: HTMLElement,
    onResize?: () => void,
): void {
    let dragging = false;

    splitterEl.addEventListener('pointerdown', (e) => {
        dragging = true;
        splitterEl.setPointerCapture(e.pointerId);
        document.body.classList.add('resizing-col');
    });

    splitterEl.addEventListener('pointermove', (e) => {
        if (!dragging) return;
        const rect = containerEl.getBoundingClientRect();
        if (rect.width <= 0) return;
        const ratio = Math.min(0.8, Math.max(0.2, (e.clientX - rect.left) / rect.width));
        leftPane.style.flex = `0 0 ${(ratio * 100).toFixed(2)}%`;
        onResize?.();
    });

    const stop = () => {
        if (!dragging) return;
        dragging = false;
        document.body.classList.remove('resizing-col');
        onResize?.();
    };
    splitterEl.addEventListener('pointerup', stop);
    splitterEl.addEventListener('pointercancel', stop);
}

export function initVerticalSplitter(
    splitterEl: HTMLElement,
    bottomPane: HTMLElement,
    containerEl: HTMLElement,
    minPx = 70,
    maxRatio = 0.55,
    onResize?: () => void,
    onCollapseChange?: (collapsed: boolean) => void,
): void {
    let dragging = false;
    let isCollapsed = false;
    let startY = 0;

    splitterEl.addEventListener('pointerdown', (e) => {
        dragging = true;
        isCollapsed = bottomPane.classList.contains('collapsed');
        startY = e.clientY;
        splitterEl.setPointerCapture(e.pointerId);
        document.body.classList.add('resizing-row');
    });

    splitterEl.addEventListener('pointermove', (e) => {
        if (!dragging) return;
        const rect = containerEl.getBoundingClientRect();
        const rawHeight = rect.bottom - e.clientY;

        if (isCollapsed) {
            // Only uncollapse once the user drags upward past a small threshold.
            if (startY - e.clientY < 8 || rawHeight < 56) return;
            isCollapsed = false;
            onCollapseChange?.(false);
        } else if (rawHeight < 48) {
            isCollapsed = true;
            startY = e.clientY;
            onCollapseChange?.(true);
            return;
        }

        const availableMax = Math.max(minPx, rect.height - splitterEl.offsetHeight);
        const maxPx = Math.max(minPx, Math.min(availableMax, rect.height * maxRatio));
        const height = Math.min(maxPx, Math.max(minPx, rawHeight));
        bottomPane.style.height = `${Math.round(height)}px`;
        onResize?.();
    });

    const stop = () => {
        if (!dragging) return;
        dragging = false;
        document.body.classList.remove('resizing-row');
        onResize?.();
    };
    splitterEl.addEventListener('pointerup', stop);
    splitterEl.addEventListener('pointercancel', stop);
}
