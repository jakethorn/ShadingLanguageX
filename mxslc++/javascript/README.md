# mxslc JavaScript (WebAssembly) Bindings

This folder contains the Emscripten (WebAssembly) bindings for the mxslc
compile / decompile pipeline, modeled on the JavaScript build used by
MaterialX itself (see the `javascript/` folder of a MaterialX checkout).

It provides a small, string-oriented JavaScript API for converting between
ShadingLanguageX (SLX) source strings and MaterialX (MTLX) XML strings.

## Building

The build script sources the Emscripten SDK, compiles MaterialX to WebAssembly,
builds the `JsMxslc` module with `-DBUILD_JS=ON`, and runs the tests.

```sh
# Run from the mxslc++ repository root:
javascript/build_javascript.sh [emsdk_location]
```

The emsdk location defaults to `../emsdk` (i.e. `$REPO/../emsdk`). The MaterialX
source tree used for the wasm build defaults to the bundled `MaterialX-src`
folder and can be overridden with the `MATERIALX_SRC` environment variable.

## Output

After a successful build the WebAssembly module is written to:

```
javascript/build/mxslc/javascript/bin/JsMxslc.js
javascript/build/mxslc/javascript/bin/JsMxslc.wasm
javascript/build/mxslc/javascript/bin/JsMxslc.data
```

`JsMxslc.data` contains the preloaded `libraries/` folder that the compiler
needs to locate the standard library and the MaterialX node definitions.

## JavaScript API

The module is an ES6 module that exports a factory function:

```js
import Mxslc from './JsMxslc.js';
const mx = await Mxslc();

// Compile an SLX string to a MTLX (MaterialX XML) string using a CompileOptions instance.
const opts = new mx.CompileOptions();
opts.version = '1.39.6';
opts.reduceGraph = true;
const mtlx = mx.compileSlxToMtlx('float z = sin(position().x);', opts);
opts.delete();

// Decompile a MTLX string back to an SLX string.
const slx = mx.decompileMtlxToSlx(mtlx);
```

The functions are synchronous and throw an `Error` if the source has errors (see [Errors](#errors)):

- `mx.compileSlxToMtlx(slx, opts)` → MTLX string.
- `mx.decompileMtlxToSlx(mtlx)` → SLX string.
- `mx.getKeywords()` → array of the SLX keywords.
- `mx.reflect()` / `mx.reflect(opts)` → `{ globals, types, functions }` of an empty program: the
  types and functions every program can use.
- `mx.reflectFromString(slx)` / `mx.reflectFromString(slx, opts)` → `{ globals, types, functions }`
  of the source. `globals` is an array of `{ name, type, defaultValue }`, and `types` and
  `functions` are sorted arrays of `{ name, scope }` (where `scope` is e.g. `'mtlx_stdlib'`,
  `'mxsl_stdlib'`, or `'global'`).

### CompileOptions

`CompileOptions` exposes the following writable properties:

- `version` (string) - the MaterialX library version to load.
- `reduceGraph` (boolean)
- `validateGraph` (boolean)
- `decompileHints` (boolean)
- `errorOnMissingGlobals` (boolean)
- `errorOnUnusedGlobals` (boolean)
- `defaultFunctionBehaviour` (`mx.FunctionBehaviour.NodeDef`, `NodeGraph`, `Inline` or `Comptime`) - how
  functions without one of these modifiers compile. Defaults to `NodeDef`.
- `entryFunction` (string) - optional entry function to invoke instead of top-level statements.

and these methods:

- `addMacro(name)` / `addMacro(name, body)` / `removeMacro(name)` / `clearMacros()` - define or remove
  preprocessor macros (flag macros or value macros).
- `addGlobal(name, value)` / `addGlobal(name, type, value)` / `clearGlobals()` - supply compile-time
  values for `global` variables. The 3-argument form accepts an explicit MaterialX/SLX type name
  (`bool`/`boolean`, `int`/`integer`, `float`, `string`, `filename`, `vec2`/`vector2`, `vec3`/`vector3`,
  `vec4`/`vector4`, `color3`, `color4`, `mat3`/`matrix33`, `mat4`/`matrix44`).
- `addSource(name, source)` / `clearSources()` - in-memory files that `#include` and `#library` can
  name, e.g. `opts.addSource('noise.mxsl', 'float grain(float s) { ... }')` for `#include "noise.mxsl"`.
- `addSearchDirectory(dir)` / `clearSearchDirectories()` / `searchDirectories()` - folders of the
  module's virtual file system to search for included files. `searchDirectories()` returns a
  `StringVector` (`size()`, `get(i)`, `delete()`).

### Errors

The thrown `Error` has these fields:

- `name` - `'CompileError'` from `compileSlxToMtlx`, `reflect` and `reflectFromString`, and `'Error'`
  from `decompileMtlxToSlx`.
- `message` - the text of every error, each a header with its category and location, then its message,
  e.g.:

  ```
  -- Runtime error ------------------------------------------------ line 2

  A value cannot be assigned to a non-mutable variable: float x
  Use the mutable modifier if you want to change a variable after its definition.
  ```

- `category` - the kind of error, e.g. `'Syntax error'`. It is `''` if there is more than one error.
- `file` - the name given to `addSource` of the file the error is in. It is left out for errors in the
  string passed to the function, if there is more than one error, and for errors that aren't in the source.
- `line` - the line the error is on. It is left out if it isn't known or if there is more than one error.
- `errors` - an array of `{ category, message, file, line }`, one for each error, with `file` and `line`
  left out when they aren't known. `message` here has no header or source lines.

The [User Guide](../../docs/UserGuide.md#error-categories) describes each category. For example:

```js
try {
    mx.compileSlxToMtlx('float x = ;\nfloat y = 1.0;\nfloat z = ;\n', opts);
} catch (e) {
    for (const error of e.errors)
        console.log(error.line, error.category, error.message);
}
// 1 Syntax error Unexpected token: ;.
// 3 Syntax error Unexpected token: ;.
```

## Testing

Tests are Playwright unit tests that run in Node (no browser required). They
live in the `tests/` folder.

```sh
cd javascript/tests
npm install
npx playwright install chromium
npm run test
```

The `build_javascript.sh` script runs the test suite automatically after the
build completes.

## CMake integration

Building the JS bindings requires configuring the project with `-DBUILD_JS=ON`
and an Emscripten SDK. The root `CMakeLists.txt` handles sourcing the Emscripten
toolchain via `MXLSC_EMSDK_PATH` (or the `EMSDK` environment variable) and only
adds this `javascript/` subdirectory when the JS build is enabled.
