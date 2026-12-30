# ShadingLanguageX — Browser Mini-IDE (WASM)

A fully client-side browser Mini-IDE for **ShadingLanguageX (SLX)** hosted on GitHub Pages. Powered by the **JsMxslc** WebAssembly compiler (running in a dedicated Web Worker), **Monaco Editor**, shared language intelligence from the official SLX VS Code extension, and real-time 3D rendering via MaterialX Playground's `<materialx-viewer>` Web Component.

## Features

- **Monaco SLX Editor** with MaterialX Playground / VS Code syntax colors, semantic macro highlighting, inline compiler diagnostics, code completion (named arguments, variables, declarations, MaterialX nodes, stdlib, `#` directives, `@`/`@@` attributes), hover cards, and parameter hints.
- **Auto-compilation as you type** in a dedicated Web Worker (with manual compile `Ctrl+Enter` and cancelable MaterialX → SLX decompilation).
- **Live 3D Preview** via `<materialx-viewer>` (`3D Preview`, `MaterialX XML`, and `Split` output modes), preserving the last valid render while fixing syntax errors.
- **Compile Settings Dialog** (`Ctrl+,`):
  - **Compile Options**: MaterialX version (`1.39.6`, `1.39.5`, `1.39.4`, `1.38.10`), default function behaviour, graph reduction/validation, missing/unused global checks, decompile hints, and entry function.
  - **Globals**: Automatically discovers `global` variables via compiler reflection (`reflectFromString`) with type-appropriate controls (color pickers, vector/matrix grids, booleans, texture filename pickers) plus custom globals.
  - **Macros**: Flag and value preprocessor macros.
- **Local Textures**: Drag-and-drop or upload local images (PNG, JPEG, WebP, EXR, HDR, TIF) and pass them directly to the 3D viewer for `image(...)` nodes.
- **Integrated Documentation**: In-app SLX Markdown docs (with "Try in Editor" buttons) and a searchable, category-filtered MaterialX Node Reference with links to the official MaterialX specification and MaterialX Playground docs.

## Layout

```
browser/
├── index.html                  # App shell (loads <materialx-viewer>)
├── package.json                # Vite, TypeScript, Monaco Editor, marked
├── vite.config.ts              # Relative base ('./') & @slx-lang alias to slx-vscode/src
├── scripts/
│   └── gen_browser_data.py     # Generates public/data/{language-data.json, stdlib.mxsl, docs.json, examples.json}
├── src/
│   ├── main.ts                 # Bootstrap & workspace orchestration
│   ├── editor/                 # Monaco setup, Monarch tokenizer, IntelliSense providers
│   ├── worker/                 # Dedicated WASM compiler Web Worker + RPC client
│   ├── preview/                # <materialx-viewer> + XML output pane & texture manager
│   └── ui/                     # Settings dialog, Docs drawer, Problems panel, splitters
├── public/
│   ├── data/                   # Generated at build time (gitignored)
│   └── lib/                    # JsMxslc.{js,wasm,data} copied at build time (gitignored)
├── dist/                       # Built static site uploaded to GitHub Pages (gitignored)
└── serve.js                    # Minimal static HTTP server
```

## Local Development

1. Place `JsMxslc.js`, `JsMxslc.wasm`, and `JsMxslc.data` in `public/lib/` (either from `../build_javascript.sh` or downloaded from a GitHub Release's `mxslc_JsMxslc_package.zip`).
2. Generate language data, docs, and examples, then start the Vite dev server:

```bash
cd mxslc++/javascript/browser
npm install
npm run gen:data
npm run dev
```

3. Build the production static site into `dist/` and serve it locally:

```bash
npm run build
node serve.js        # -> http://localhost:8080
```

## CI / Deployment

`.github/workflows/build-js.yml` runs `mxslc++/javascript/build_javascript.sh`, which builds `JsMxslc` with Emscripten, runs the Playwright WASM unit tests, copies the WASM artifacts into `browser/public/lib/`, runs `gen_browser_data.py`, builds `browser/dist/`, and deploys `browser/dist/` to GitHub Pages on pushes to `main` (or manual dispatch with `deploy=true`).
