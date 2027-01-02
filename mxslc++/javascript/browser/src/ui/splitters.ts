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
): void {
    let dragging = false;

    splitterEl.addEventListener('pointerdown', (e) => {
        if (bottomPane.classList.contains('collapsed')) return;
        dragging = true;
        splitterEl.setPointerCapture(e.pointerId);
        document.body.classList.add('resizing-row');
    });

    splitterEl.addEventListener('pointermove', (e) => {
        if (!dragging) return;
        const rect = containerEl.getBoundingClientRect();
        const availableMax = Math.max(minPx, rect.height - splitterEl.offsetHeight);
        const maxPx = Math.max(minPx, Math.min(availableMax, rect.height * maxRatio));
        const height = Math.min(maxPx, Math.max(minPx, rect.bottom - e.clientY));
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
