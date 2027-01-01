#!/usr/bin/env python3
"""Generate static data files for the SLX browser Mini-IDE.

Writes into mxslc++/javascript/browser/public/data/:
  - language-data.json  (keywords, types, aliases, MaterialX node signatures, spec links)
  - stdlib.mxsl         (copy of mxslc++/libraries/stdlib.mxsl)
  - docs.json           (SLX Markdown documentation from docs/ and examples/)
  - examples.json       (curated SLX examples from docs/BasicExamples/ and examples/)

Reuses the MaterialX library parser and spec-link builder from
tools/vscode_extension/gen_extension.py so the browser IDE and VS Code
extension stay in sync.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
import shutil
import subprocess
import sys
from pathlib import Path

BROWSER_DIR = Path(__file__).resolve().parent.parent
REPO_ROOT = BROWSER_DIR.parent.parent.parent
GEN_EXTENSION_PATH = REPO_ROOT / "tools" / "vscode_extension" / "gen_extension.py"
STDLIB_MXSL = REPO_ROOT / "mxslc++" / "libraries" / "stdlib.mxsl"
DEFAULT_JS_BIN = REPO_ROOT / "mxslc++" / "javascript" / "build" / "mxslc" / "javascript" / "bin"
PUBLIC_DATA_DIR = BROWSER_DIR / "public" / "data"
PUBLIC_LIB_DIR = BROWSER_DIR / "public" / "lib"
PUBLIC_EXAMPLES_DIR = BROWSER_DIR / "public" / "examples"

COMPILER_NAMES_SCRIPT = """
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const [jsFile, ...versions] = process.argv.slice(1);
const libDir = path.dirname(jsFile);
const factory = (await import(pathToFileURL(jsFile).href)).default;
const mx = await factory({ locateFile: (file) => path.join(libDir, file), print: () => {} });
const names = { keywords: mx.getKeywords(), types: {}, functions: {} };
for (const version of versions) {
    const opts = new mx.CompileOptions();
    opts.version = version;
    const reflection = mx.reflect(opts);
    names.types[version] = reflection.types
        ? [...new Set(reflection.types.map((t) => t.name))].sort()
        : reflection.typeNames;
    names.functions[version] = reflection.functions
        ? [...new Set(reflection.functions.map((f) => f.name))].sort()
        : reflection.functionNames;
    opts.delete();
}
process.stdout.write(JSON.stringify(names));
"""

SLX_DOCS = [
    {
        "id": "hello-slx",
        "title": "Hello, SLX!",
        "description": "Step-by-step introduction to writing your first SLX shader.",
        "path": "examples/HelloSLX.md",
    },
    {
        "id": "language-spec",
        "title": "Language Specification",
        "description": "Complete reference for SLX syntax, types, functions, control flow, and preprocessor directives.",
        "path": "docs/LanguageSpecification.md",
    },
    {
        "id": "user-guide",
        "title": "User Guide",
        "description": "Compiler usage, options, globals, macros, and error categories.",
        "path": "docs/UserGuide.md",
    },
    {
        "id": "basic-examples",
        "title": "Basic Examples",
        "description": "Walkthrough of common shading patterns in SLX.",
        "path": "docs/BasicExamples.md",
    },
]

HOUDINI_EXAMPLES_DIR = REPO_ROOT / "tools" / "houdini" / "slx" / "examples"


def format_example_name(stem: str) -> str:
    """Turn '03_hex_tiles' into 'Hex Tiles'."""
    import re
    cleaned = re.sub(r"^\d+[_\-\s]*", "", stem)
    return " ".join(word.capitalize() for word in cleaned.replace("-", "_").split("_") if word) or stem


def load_gen_extension():
    spec = importlib.util.spec_from_file_location("gen_extension", GEN_EXTENSION_PATH)
    if spec is None or spec.loader is None:
        sys.exit(f"error: could not load {GEN_EXTENSION_PATH}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def find_js_mxslc(explicit_dir: str | None) -> Path | None:
    candidates = []
    if explicit_dir:
        candidates.append(Path(explicit_dir))
    candidates.extend([PUBLIC_LIB_DIR, DEFAULT_JS_BIN])
    for folder in candidates:
        for name in ("JsMxslc.js", "JsMxslc.mjs"):
            candidate = folder / name
            if candidate.exists():
                return candidate
    return None


def load_compiler_names_from_js(js_file: Path, versions: list[str]) -> dict | None:
    node = shutil.which("node")
    if node is None:
        print("  Warning: node not found; falling back to static language extraction.")
        return None
    # Node requires ESM files to be loaded via .mjs or package "type": "module".
    # mxslc++/javascript/package.json sets "type": "module", so JsMxslc.js works directly.
    result = subprocess.run(
        [node, "--input-type=module", "-e", COMPILER_NAMES_SCRIPT, str(js_file), *versions],
        capture_output=True,
        text=True,
        check=False,
    )
    if result.returncode != 0:
        print(f"  Warning: couldn't query JsMxslc ({result.stderr.strip()}); falling back to static extraction.")
        return None
    return json.loads(result.stdout)


def fallback_compiler_names(gen_ext, versions: list[str], nodes: dict) -> dict:
    """Fallback when JsMxslc.js has not been built yet (e.g. pure frontend dev)."""
    grammar_path = REPO_ROOT / "tools" / "vscode_extension" / "slx-vscode" / "syntaxes" / "slx.tmLanguage.json"
    keywords = set(gen_ext.CONTROL_KEYWORDS) | set(gen_ext.MODIFIER_KEYWORDS) | set(gen_ext.SPECIAL_KEYWORDS) | set(gen_ext.LANGUAGE_CONSTANTS)
    types = set(gen_ext.load_stdlib_aliases().keys()) | set(gen_ext.load_stdlib_aliases().values()) | {
        "float", "integer", "boolean", "string", "filename", "color3", "color4",
        "vector2", "vector3", "vector4", "matrix33", "matrix44", "BSDF", "EDF", "VDF",
        "surfaceshader", "displacementshader", "volumeshader", "lightshader", "material", "void",
    }
    if grammar_path.exists():
        import re
        text = grammar_path.read_text(encoding="utf-8")
        for match in re.findall(r'"match"\s*:\s*"\\\\b\(([^)]+)\)\\\\b"', text):
            words = [w for w in match.split("|") if re.fullmatch(r"[A-Za-z_]\w*", w)]
            if "if" in words or "else" in words or "using" in words or "node" in words:
                keywords.update(words)
    functions = sorted(nodes.keys())
    return {
        "keywords": sorted(keywords),
        "types": {v: sorted(types) for v in versions},
        "functions": {v: functions for v in versions},
    }


def build_language_data(gen_ext, js_dir: str | None, skip_spec_links: bool) -> dict:
    versions = gen_ext.find_materialx_versions()
    nodes = gen_ext.load_node_signatures(versions)
    js_file = find_js_mxslc(js_dir)
    names = load_compiler_names_from_js(js_file, versions) if js_file else None
    if names is None:
        names = fallback_compiler_names(gen_ext, versions, nodes)

    keywords = set(names["keywords"])
    all_keywords = keywords | gen_ext.LANGUAGE_CONSTANTS
    types = set().union(*names["types"].values())
    functions = set().union(*names["functions"].values())
    spec_links = {} if skip_spec_links else gen_ext.load_spec_links(list(nodes))

    return {
        "versions": versions,
        "keywords": {
            "control": sorted(gen_ext.CONTROL_KEYWORDS),
            "modifiers": sorted(gen_ext.MODIFIER_KEYWORDS),
            "constants": sorted(gen_ext.LANGUAGE_CONSTANTS),
            "other": sorted(keywords - gen_ext.CONTROL_KEYWORDS - gen_ext.MODIFIER_KEYWORDS - gen_ext.LANGUAGE_CONSTANTS),
            "all": sorted(all_keywords),
        },
        "types": sorted(types),
        "aliases": dict(sorted(gen_ext.load_stdlib_aliases().items())),
        "builtinFunctions": sorted(functions),
        "nodes": nodes,
        "specLinks": spec_links,
    }


def build_docs() -> list[dict]:
    docs = []
    for entry in SLX_DOCS:
        source = REPO_ROOT / entry["path"]
        if not source.exists():
            print(f"  Warning: missing doc {source}")
            continue
        docs.append({
            "id": entry["id"],
            "title": entry["title"],
            "description": entry["description"],
            "sourcePath": entry["path"],
            "markdown": source.read_text(encoding="utf-8"),
        })
    return docs


def find_example_image(stem: str) -> str | None:
    if not PUBLIC_EXAMPLES_DIR.is_dir():
        return None
    for ext in (".png", ".jpg", ".jpeg", ".webp"):
        candidate = PUBLIC_EXAMPLES_DIR / f"{stem}{ext}"
        if candidate.exists():
            return f"examples/{candidate.name}"
    return None


def build_examples() -> list[dict]:
    examples = []
    if not HOUDINI_EXAMPLES_DIR.is_dir():
        print(f"  Warning: missing Houdini examples directory {HOUDINI_EXAMPLES_DIR}")
        return examples
    for path in sorted(HOUDINI_EXAMPLES_DIR.glob("*.mxsl")):
        entry = {
            "id": path.stem,
            "name": format_example_name(path.stem),
            "category": "Examples",
            "description": path.name,
            "code": path.read_text(encoding="utf-8"),
        }
        image = find_example_image(path.stem)
        if image:
            entry["image"] = image
        examples.append(entry)
    return examples


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate static data for the SLX browser Mini-IDE.")
    parser.add_argument("--js-build-dir", default=None, help="Directory holding JsMxslc.{js,wasm,data}.")
    parser.add_argument("--skip-spec-links", action="store_true", help="Do not fetch MaterialX spec links over the network.")
    args = parser.parse_args()

    gen_ext = load_gen_extension()
    PUBLIC_DATA_DIR.mkdir(parents=True, exist_ok=True)

    print("Generating browser Mini-IDE data...")
    language = build_language_data(gen_ext, args.js_build_dir, args.skip_spec_links)
    (PUBLIC_DATA_DIR / "language-data.json").write_text(
        json.dumps(language, separators=(",", ":")) + "\n", encoding="utf-8"
    )
    shutil.copy2(STDLIB_MXSL, PUBLIC_DATA_DIR / "stdlib.mxsl")

    # Build the exact VS Code TextMate grammar and theme rules from gen_extension.py
    grammar = gen_ext.build_grammar(language)
    syntax_payload = {
        "grammar": grammar,
        "tokenColors": {
            "dark": gen_ext.build_textmate_rules(grammar, "dark", "#d4d8e0"),
            "light": gen_ext.build_textmate_rules(grammar, "light", "#24292f"),
        },
        "colors": gen_ext.PLAYGROUND_COLORS,
    }
    (PUBLIC_DATA_DIR / "syntax.json").write_text(
        json.dumps(syntax_payload, separators=(",", ":")) + "\n", encoding="utf-8"
    )

    docs = build_docs()
    (PUBLIC_DATA_DIR / "docs.json").write_text(
        json.dumps(docs, separators=(",", ":")) + "\n", encoding="utf-8"
    )

    examples = build_examples()
    (PUBLIC_DATA_DIR / "examples.json").write_text(
        json.dumps(examples, separators=(",", ":")) + "\n", encoding="utf-8"
    )

    print(f"  language-data.json: {len(language['nodes'])} nodes, {len(language['specLinks'])} spec links")
    print(f"  syntax.json:        TextMate grammar + dark/light rules")
    print(f"  docs.json:          {len(docs)} documents")
    print(f"  examples.json:      {len(examples)} examples")
    print(f"  Output directory:   {PUBLIC_DATA_DIR}")


if __name__ == "__main__":
    main()
