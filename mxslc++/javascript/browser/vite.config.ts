import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { defineConfig } from 'vite';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const slxLangDir = path.resolve(__dirname, '../../../tools/vscode_extension/slx-vscode/src');

export default defineConfig({
    // Relative base so the static bundle works on GitHub Pages subpaths
    // (e.g. /ShadingLanguageX/), localhost, and offline release zips alike.
    base: './',
    resolve: {
        alias: {
            '@slx-lang': slxLangDir,
        },
    },
    worker: {
        format: 'es',
    },
    build: {
        outDir: 'dist',
        emptyOutDir: true,
        target: 'es2022',
        sourcemap: false,
    },
    server: {
        port: 8080,
        fs: {
            allow: [path.resolve(__dirname, '../../..')],
        },
    },
});
