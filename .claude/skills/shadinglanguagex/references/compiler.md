# Using the compiler (mxslc++)

The compiler is written in C++ and has Python bindings (`pip install mxslcxx`, then `import mxslc`) and
JavaScript/WASM bindings. The package name is `mxslcxx` but the module name is `mxslc`. It runs on
Linux, macOS and Windows with Python 3.9+.

Web tools that embed the compiler:

- the official converter, *SLX to MTLX Converter* (https://jakethorn.github.io/ShadingLanguageX/),
- *MaterialX Playground*, an SLX editor with a live MaterialX view and decompilation,
- *ShadingLanguageX Playground*, which has a project gallery.

## Command line

```text
mxslc [compile|decompile] <input-file> [options]
mxslc @options.rsp
```

| Option | Meaning |
|---|---|
| *(action)* `compile` (default) / `decompile` | Compile `.mxsl` to `.mtlx`, or decompile `.mtlx` to `.mxsl` |
| `-o, --output-file PATH` | Output path. Defaults to the input path with its extension swapped |
| `-v, --version VERSION` | Target MaterialX version (default `1.39.6`). `1.38` means 1.38.10 and `1.39` means 1.39.6. `#version` in the source overrides it |
| `-f, --func NAME` | Entry function, called after the file has executed |
| `-a, --args V...` | Entry-function arguments, consumed until the next option |
| `-g, --globals NAME VALUE ...` | Values for `global` variables. Repeatable, and takes pairs until the next option |
| `--missing-globals-ok` | A `global` without a value uses its initialiser or the type's default |
| `--unused-globals-ok` | Allow globals that are provided but never declared or used |
| `--no-reduce-graph` | Turn off compile-time folding (named constructors and `comptime` still fold) |
| `--no-validate-graph` | Skip `MaterialX::Document::validate()` |
| `--default-function-behaviour B` | `nodedef` (default), `nodegraph`, `inline` or `comptime`: how functions without one of those modifiers compile. Functions with one keep it |
| `-d, --debug` | Interactive step debugger (see below) |
| `--decompile-hints` | Developer option: adds decompiler hint attributes to the output and defines the macro `__DC_HINTS__` |
| `-h, --help` | Print help. It also prints a harmless "Invalid input file path: -h" |

**CLI values** for `-a` and `-g` are parsed as literals: `true`/`false`, integers, floats (`-1.1` is a
value, not an option), and **double-quoted strings**. In a shell, quote the quotes:
`-a '"brick.png"'` or `-g space '"world"'`. An unquoted word is an error. Only bool, int, float and
string values can be passed this way. Vectors, colours, matrices and structs need the API. A string
converts to `filename`, and an int to float.

The CLI can't define macros, add search directories or include files. Use `#define`, `#include` and
`#library` in the source, or the API.

**Response files** (`mxslc @file.rsp`): whitespace- or newline-separated arguments, with `#` starting a
comment, and quotes kept as written (so `"world"` stays a string literal). The input path is resolved
relative to the `.rsp` file's directory first. Arguments after `@file` are ignored.

```text
# shader.rsp
shader.mxsl -o out/shader.mtlx -v 1.39.6
-f main -a 0.5 "brick.png" true
-g roughness 0.2 tint_strength 1
--no-reduce-graph
```

**Errors** go to stderr, and the exit code is 1. Each error starts with a header giving its category and
location, then the message, then the source lines around it:

```text
[ERROR] -- Runtime error -------------------------------------------- shader.mxsl:2

A value cannot be assigned to a non-mutable variable: float x
Use the mutable modifier if you want to change a variable after its definition.

   1 | float x = 1.0;
-> 2 | x = 2.0;
```

The location is `file:line`, `line N` for source passed as a string, or nothing when the error isn't in
the source. Syntax and scanning errors don't stop the compiler: it skips to the next statement and goes
on, so one run can report several, numbered under *The ShadingLanguageX compiler encountered N errors:*.
Fix them from the first. Later ones can be caused by earlier ones.

The categories are *Syntax*, *Scanning*, *Preprocess*, *Type*, *Value*, *Runtime*, *Function resolution*,
*Template*, *Attribute*, *Serialize* and *MaterialX error*, and the general *Compile error*, for problems
in the source. *IO error* is a file that can't be found or read, and *Configuration error* is a bad option,
such as an unknown MaterialX version. *Decompile error* comes from the decompiler. *Internal error* is a
compiler bug, or a document that fails MaterialX validation.

**Debugger** (`-d`): before each top-level statement of the main file, the terminal shows three columns:
the variables in scope with their values, the source (with the current line), and the XML so far
(changed lines highlighted). Use it to see which nodes each statement creates.

## Python API

```python
import mxslc
import MaterialX as mx  # only needed for vector/color/matrix values

mtlx: str = mxslc.compile_string_to_string(src)                 # optional opts
mtlx: str = mxslc.compile_file_to_string("a.mxsl", opts)
path = mxslc.compile_file_to_file("a.mxsl")                     # -> a.mtlx; or (src, dst) or (src, opts)
path = mxslc.compile_string_to_file(src, "out.mtlx")            # or (src, opts) with opts.output_file set
gs = mxslc.reflect_from_file("a.mxsl", opts).globals           # also _from_string; each has .name, .type ("color3"),
                                                                # .default_value (opts' value, else initializer or type
                                                                # default; None if runtime)
r = mxslc.reflect_from_string(src)                              # r.types (list[TypeInfo]), r.functions (list[FunctionInfo]):
                                                                # sorted, unique per (name, scope), each with .name and .scope
                                                                # ("mtlx_stdlib", "mxsl_stdlib", "global"); types include aliases
                                                                # and void/auto/T; functions are nodes + stdlib + methods,
                                                                # without keyword nodes or __ops__
r = mxslc.reflect(opts)                                         # an empty program: what every program can use (opts optional)
kws: list[str] = mxslc.get_keywords()                           # sorted

slx: str = mxslc.decompile_file_to_string("a.mtlx")
slx: str = mxslc.decompile_string_to_string(xml)
path = mxslc.decompile_file_to_file("a.mtlx")                   # -> a.mxsl; or (src, dst)
path = mxslc.decompile_string_to_file(xml, "a.mxsl")

d = mxslc.Decompiler("a.mtlx")                                  # a str is XML text if it starts with '<', else a file path
d.decompile_document(); d.decompile_node("y", with_dependencies=True)
d.decompile_node_def("ND_foo"); d.decompile_node_graph("NG_foo", with_dependencies=False)
```

`CompileOptions` constructor keywords, all optional, are also readable and writable attributes:

| Field | Default | Notes |
|---|---|---|
| `output_file` | `None` | used by `*_to_file` |
| `version` | `"1.39.6"` | MaterialX library version |
| `macros` | `[]` | items: `"NAME"`, `("NAME", "body")` or `mxslc.Macro("NAME", "body")` |
| `search_directories` | `[]` | extra directories for `#include`/`#library` and `libraries/` |
| `includes` | `[]` | files included before the main source, as if `#include`d at the top |
| `libraries` | `[]` | `.mtlx` files whose NodeDefs become callable, as with `#library` |
| `globals` | `{}` | `{"name": value}` |
| `error_on_missing_globals` | `True` | |
| `error_on_unused_globals` | `True` | |
| `func_name` | `None` | entry function |
| `func_args` | `[]` | entry-function arguments |
| `reduce_graph` | `True` | |
| `validate_graph` | `True` | |
| `default_function_behaviour` | `FunctionBehaviour.NodeDef` | `mxslc.FunctionBehaviour.NodeDef`, `NodeGraph`, `Inline` or `Comptime`: how functions without a `nodedef`, `nodegraph`, `inline` or `comptime` modifier compile |
| `sources` | `{}` | in-memory files `{"path/as/written.mxsl": "code"}`, checked before the file system. Methods: `add_source`, `remove_source`, `clear_sources`, `has_source`, `get_source` |

**Value conversion** for `globals` and `func_args`:

- `bool`, `int`, `float` and `str` map to bool, integer, float and string. A string can fill a
  `filename`.
- `os.PathLike` maps to filename.
- `mx.Vector2/3/4`, `mx.Color3/4` and `mx.Matrix33/44` map to the matching type.
- A plain `list`/`tuple` maps to an **unnamed struct** of the converted elements, so
  `{"light": [mx.Vector3(0, 10, 0), mx.Vector3(0, -1, 0), "world"]}` fills
  `global {vec3 pos, vec3 dir, string space} light;`, matching fields in order. A list of numbers
  (ints or floats) converts to a vector or colour of the same size, so `{"c": [1, 0.5, 0]}` fills a
  `global color3 c`.
- `mxslc.create_variable(value)` builds the same thing explicitly, and `.value` reads it back.

```python
opts = mxslc.CompileOptions(
    globals={"tint": mx.Color3(1, 0.2, 0.2), "rough": 0.3},
    macros=["USE_RAIN", ("OCTAVES", "4")],
    func_name="main", func_args=[0.5, "brick.png"],
    sources={"utils.mxsl": "inline float sq(float x) { return x * x; }"},
)
mtlx = mxslc.compile_string_to_string('#include "utils.mxsl"\n...', opts)
```

**Errors** raise `mxslc.ShadingLanguageXError`, a subclass of `RuntimeError`. `str(e)` is the text the CLI
prints. The exception also has:

- `category`, e.g. `"Syntax error"`,
- `message`, without the header or source lines,
- `file`, the path or in-memory source key the error is in, or `None` for the string being compiled,
- `line`, or `None` when it isn't known,
- `errors`, every error as an `mxslc.ErrorInfo` with the same four fields and `str()`.

When there are several errors, the exception's own `category` is `""` and `line` is `None`, so read
`errors`:

```python
try:
    mtlx = mxslc.compile_file_to_string("a.mxsl")
except mxslc.ShadingLanguageXError as e:
    for err in e.errors:
        print(f"{err.file}:{err.line}: {err.category}: {err.message}")
```

There is also a small CLI, `python -m mxslc compile in.mxsl [-o out.mtlx]`, along with
`python -m mxslc decompile in.mtlx [-o out.mxsl]` and `python -m mxslc version`. It takes no other
options.

## C++ API

Link `mxslc_lib` and include `include/`. Everything lives in `namespace mxslc`.

```cpp
#include "compile.h"           // compile_to_document / compile_to_string / compile_to_file
#include "CompileOptions.h"
#include "decompile/decompile.h"  // decompile_to_string / decompile_to_file
#include "decompile/Decompiler.h"

mxslc::CompileOptions opts;
opts.version = "1.39.6";
opts.reduce_graph = false;
opts.add_macro("USE_DISP");             // or add_macro("SCALE", "0.2")
opts.add_search_directory("shaders/lib");
opts.add_source("utils.mxsl", code);
opts.add_include("common.mxsl");         // also add_library("nodes.mtlx")
opts.add_global("roughness", 0.2f);     // Primitive, or VarPtr via create_variable(...)
opts.set_entry_function("main");
opts.add_entry_function_argument(1.0f);
opts.output_file = "out.mtlx";

MaterialX::DocumentPtr doc = mxslc::compile_to_document(fs::path{"a.mxsl"}, opts);
std::string xml = mxslc::compile_to_string(std::string{"float f = 1.0;"});   // string = source code
fs::path out = mxslc::compile_to_file(fs::path{"a.mxsl"}, fs::path{"a.mtlx"});
```

A `std::string` argument is source code and an `fs::path` is a file. Every error is an
`mxslc::ShadingLanguageXError` (`error_handling/errors/ShadingLanguageXError.h`), with `category()`,
`message()`, `debug_info()` (`path()`, null when unknown, and `line()`, 0 when unknown) and `what()`, the
text the CLI prints. Its subclasses are `CompileError` (with `FunctionResolutionError`), `IOError`,
`ConfigurationError`, `DecompileError` and `InternalError` (with `MaterialXValidateError`). Several errors
are thrown together as an `AggregateError`, whose `errors()` lists them. `Decompiler` has the methods
`decompile_document()`, `decompile_node(name, with_dependencies)`, `decompile_node_def(...)` and
`decompile_node_graph(...)`, and can be constructed from a path, an XML string or a `DocumentPtr`.

## JavaScript / WASM

```js
import Mxslc from './JsMxslc.js';
const mx = await Mxslc();
const opts = new mx.CompileOptions();
opts.version = '1.39.6';
opts.reduceGraph = true;               // also errorOnMissingGlobals, errorOnUnusedGlobals
opts.defaultFunctionBehaviour = mx.FunctionBehaviour.Inline;    // or NodeDef (default), NodeGraph, Comptime
opts.addSource('utils.mxsl', code);    // also clearSources, addSearchDirectory, clearSearchDirectories, searchDirectories()
const mtlx = mx.compileSlxToMtlx(src, opts);     // throws an Error named 'CompileError', see below
const slx = mx.decompileMtlxToSlx(mtlx);
const keywords = mx.getKeywords();               // array of strings
const { types, functions } = mx.reflect(opts);        // arrays of { name, scope }, as in Python, for an empty
                                                      // program; opts optional
const { globals } = mx.reflectFromString(src, opts);  // also types, functions; opts optional; globals are
                                                      // { name, type, defaultValue }, with vectors/colors
                                                      // as arrays, matrices as arrays of rows, runtime as null
opts.delete();
```

The JS API can't pass globals or an entry function, or compile or reflect a file.

A failed compile or reflect throws an `Error` named `'CompileError'`, and a failed decompile one named
`'Error'`. Its `message` is the text the CLI prints. A compiler error also has `category`, `file` and
`line` (both left out when unknown), and `errors`, an array of `{ category, message, file, line }`, one
per error.

## MaterialX versions and library lookup

- The compiler needs `libraries/stdlib.mxsl` (the SLX prelude) and `libraries/<version>/` (a copy of
  MaterialX's `libraries` folder). Builds ship versions 1.38.10, 1.39.4, 1.39.5 and 1.39.6.
- It looks for `libraries/` in these places, in order: the main source's directory (MaterialX libraries
  only, not `stdlib.mxsl`), the `search_directories` you added, the current working directory, the Python
  module directory, and the executable directory. To add a version, copy a MaterialX release's
  `libraries` folder to `libraries/<x.y.z>` in any of those places.
- A `libraries/` folder in the working directory **overrides the bundled one**. Running an installed
  compiler from inside an mxslc++ checkout picks up that checkout's `stdlib.mxsl`. If it doesn't match
  the binary, you get errors located in it, like `-- Syntax error ---- stdlib.mxsl:434`.
- The output's `<materialx version>` is major.minor. Validation runs only for 1.39 documents; older ones
  print *Document version (1.38) is too old to be validated*.
- Libraries are cached between compiles in the same process.

## Decompiler

`mxslc decompile a.mtlx -o a.mxsl`, or the API calls above, turns MaterialX back into readable SLX.
It reconstructs operators (`add` becomes `+`, and the logical nodes become `and`, `or`, `xor` and `not`),
swizzles (`p.zx`), constructors, if-expressions, switch-expressions, `geomprop` variables, functions from
NodeDef/NodeGraph pairs (marked `[[nodedef]]`), nodegraph and parameterless functions, attributes, and
destructured multi-output nodes. Nodes without a NodeDef, e.g., custom or namespaced nodes, become node
expressions (`vec3 n = node normalmap2(in = normals, scale = 0.1);`, `node karma:foo<float>` elsewhere),
and so do nodes whose category can't be called by name (`node and<bool>(...)`). Its output compiles again:

```text
{float outx, float outy} var_2 = separate2(texcoord() * 10.0);
float seed = floor(var_2.outx) + floor(var_2.outy) * 10.0;
[[nodedef]]
float add_one(float x)
{
    return x + 1.0;
}
```

Use it to learn the SLX form of an existing graph, or to port `.mtlx` files. It decompiles only what is in
the document: it can't recover loops or source-level names of folded values, nodegraph functions
with nonlocals are a known weak spot, and multi-output nodes without a NodeDef can't be decompiled yet. `with_dependencies=True` also emits every element the requested
element depends on. A missing file is an *IO error*, and XML that MaterialX can't read is a *Decompile
error* with MaterialX's message, e.g. `XML parse error (Error parsing start element tag at character 29)`.

## Common errors and fixes

| Message (abridged) | Cause | Fix |
|---|---|---|
| `No function could be found with the name: vec3.` | `vec3(...)` call syntax | `vec3{...}` |
| `No function could be found with the name: pow.` (also `mod`, `abs`, `length`, `lerp`, `log`, `cross`) | GLSL names | see the mapping table in stdlib.md |
| `The function signature is ambiguous: image(filename)`, then *Possible matches* | return-type overload in an untyped context | `color3 c = image(...);` or `image<color3>(...)` |
| `The function signature is ambiguous: vector3 __vector3__(float, float)` | wrong constructor arity | give every component or a valid vector/scalar mix |
| `A value cannot be assigned to a non-mutable variable: float x` | missing `mutable` (variable, param, loop var, struct, out target) | declare `mutable` |
| `You are trying to use a value that is not known at compile-time ...` | runtime value in an `if` statement, loop range or `comptime` context, or a non-inline function param used that way | if-expression, or `inline` function, or compile-time value |
| `A non compile-time value cannot be assigned to a comptime variable.` | node assigned to `comptime` var or param | remove `comptime` or pass a constant |
| `Division by zero.` | `/`, `%` or `remap` with a zero divisor known at compile time, including one component of a vector, or a missing global (0 under `--missing-globals-ok`) | change the constant, or pass a non-zero global |
| `Missing else branch in if-expression.` | `T x = if (c) { a };` in a definition | add `else`, or define first then `x = if (c) { a };` |
| `Unexpected token: &&.` / `\|\|` / `Unsupported character: ?.` | C operators | `and`, `or`, if-expression |
| `Unexpected token: and.` at `and(`, `or(` or `xor(` | these nodes are keywords, not functions | `a and b`, `a or b`, `a xor b` |
| `Unexpected token: ...` just after a `\|` inside `\|...\|` | the `\|` operator in an absolute value | `or`, or `absval(...)` |
| `Node expression arguments must be named.` | a positional argument in `node foo(...)` | `node foo(in = x)` |
| `Unable to infer the type of the node expression` | a node expression in an untyped context | `node foo<float>(...)` or a typed destination |
| *Internal error* listing the document, with `Node interface error: Input 'in2' doesn't match declaration` | a node expression whose category has NodeDefs, but none with these types | match the NodeDef's types (`2.0`, not `2`), or call the function |
| `Unexpected token: =.` in `for (int i = 0:3)` | old loop syntax | `for (int i from 0 to 3)` |
| `Unexpected token: =.` in a switch | `default=x` | `default: x` |
| `An expression of type integer cannot be assigned to a variable of type float.` | int variable into a float | `float{i}` |
| `Variable of type 'vector3' does not have a port or swizzle with the name: r.` | `rgba` on a vector, or `xyzw` on a colour | use the matching letter set, or convert |
| `Invalid swizzle: rg.` (reported as an *Internal error*, without a line) | 2-channel colour swizzle | `vec2{c.r, c.g}`, or use a color3 swizzle |
| `Temporary variable being passed to ref or out parameter 'x'.` | expression passed to out/ref | pass a mutable variable |
| `Cannot access nonlocal variables in parameterless function.` | `=>` function touching outer vars | pass values as parameters (normal function) |
| `Arguments cannot be passed to nodegraph functions.` | `f(1)` on a `nodegraph` function | set defaults, or use a normal function |
| `No value was passed to the compiler for the global variable 'x'.` / `Values for the following global variables were passed to the compiler, but were not used: y.` | globals mismatch | pass `-g`, or use `--missing-globals-ok` / `--unused-globals-ok` |
| `Non-void function 'f' did not return a value.` | missing return on some path | return on every compile-time path |
| `No function could be found with the name: g.` for a function defined later | used before definition | move the definition up |
| `Type not defined: Point.` | type used before `using`/`class` | define first |
| `Variable with the name 'x' already defined in a.mxsl:1.` | duplicate definition (also across `#include`s) | rename, or assign instead |
| `Function already defined in a.mxsl:1: float f(float).` | a second function with the same return type, name and parameter types in the same scope; parameter names don't count | rename it, or change a parameter type to make an overload |
| `Integer value out of range: 99999999999.` | an integer literal too big for 32 bits | write a float, `99999999999.0` |
| `File x could not be found.`, then *Searched paths* | include or library path | check the search order in language.md §17 |
| `MaterialX version 2.70.3 libraries could not be found.` | unknown version | use a bundled version, or add libraries |
| `Index out of range (index: 100, range: 99).` / `Switch expression has multiple default cases.` | switch limits | indices 0-99, a single `default:` |
| *Internal error* listing the document, then *produced an invalid MaterialX document* | the produced document fails MaterialX validation | inspect the XML; `--no-validate-graph` to bypass |
| errors located in `stdlib.mxsl` | a different version's `libraries/stdlib.mxsl` was found first (often in the working directory) | run from another directory, or fix the search paths |
