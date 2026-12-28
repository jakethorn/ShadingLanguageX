//
// Created by mxslc contributors
//
// Emscripten (WebAssembly) bindings for the mxslc compile / decompile
// pipeline. This exposes a small, string-oriented JavaScript API so that SLX
// source strings can be compiled to MaterialX (MTLX) XML strings and MTLX XML
// strings can be decompiled back to SLX source strings.
//
// The module is exported as an ES6 module that can be consumed from Node.js or
// a browser:
//
//     import Mxslc from './JsMxslc.js';
//     const mx = await Mxslc();
//     const opts = new mx.CompileOptions();
//     const mtlx = mx.compileSlxToMtlx('float x = add(1.0, 2.0);', opts);
//     const slx  = mx.decompileMtlxToSlx(mtlx);
//     opts.delete();
//
// A root source that #includes sibling files the browser only has as
// in-memory strings can supply them through the compile options, rather than
// them having to exist on the (virtual) file system:
//
//     const opts = new mx.CompileOptions();
//     opts.addSource('colors.mxsl', 'const color3 RED = color3{1, 0, 0};');
//     const mtlx = mx.compileSlxToMtlx(
//         '#include "colors.mxsl"\nstandard_surface(base_color=RED);', opts);
//     opts.delete();
//

#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <exception>

#include "compile.h"
#include "CompileOptions.h"
#include "decompile/decompile.h"
#include "error_handling/errors/AggregateError.h"
#include "reflection/reflect.h"
#include "runtime/Type.h"
#include "runtime/variables/Variable.h"
#include "Primitive.h"

#include "common.h"

namespace ems = emscripten;

namespace
{
    void set_location(ems::val& object, const mxslc::DebugInfo& debug_info)
    {
        if (debug_info.path())
            object.set("file", debug_info.path()->string());
        if (debug_info.line() > 0)
            object.set("line", debug_info.line());
    }

    ems::val to_js_object(const mxslc::ShadingLanguageXError& error)
    {
        ems::val object = ems::val::object();
        object.set("category", error.category());
        object.set("message", error.message());
        set_location(object, error.debug_info());
        return object;
    }

    ems::val get_errors(const mxslc::ShadingLanguageXError& error)
    {
        ems::val errors = ems::val::array();
        if (const auto* aggregate = dynamic_cast<const mxslc::AggregateError*>(&error))
        {
            for (const mxslc::ShadingLanguageXError& e : aggregate->errors())
                errors.call<void>("push", to_js_object(e));
        }
        else
        {
            errors.call<void>("push", to_js_object(error));
        }
        return errors;
    }

    // Convert a C++ exception into a proper JavaScript Error and throw it.
    // Embind's default translation of a C++ exception crossing the boundary
    // surfaces an opaque value with no usable `.message` on the JS side, so we
    // catch and rethrow as a real Error carrying the exception's text.
    [[noreturn]] void rethrow_as_js_error(const std::exception& e, const char* name)
    {
        ems::val err = ems::val::global("Error").new_(std::string(e.what()));
        err.set("name", std::string(name));
        if (const auto* error = dynamic_cast<const mxslc::ShadingLanguageXError*>(&e))
        {
            err.set("category", error->category());
            set_location(err, error->debug_info());
            err.set("errors", get_errors(*error));
        }
        err.throw_();
    }

    // Bound as prototype methods: embind passes the instance as the first
    // argument. They exist because embind has no conversion from a JavaScript
    // string to fs::path, which the CompileOptions search API takes.
    void add_search_directory(mxslc::CompileOptions& opts, const std::string& dir)
    {
        opts.add_search_directory(fs::path{dir});
    }

    std::vector<std::string> get_search_directories(mxslc::CompileOptions& opts)
    {
        std::vector<std::string> dirs;
        for (const fs::path& dir : opts.search_directories())
            dirs.push_back(dir.string());
        return dirs;
    }

    // Compile an SLX source string to a MaterialX (MTLX) XML string using
    // the given compile options.
    std::string compile_slx_to_mtlx(const std::string& source,
                                    const mxslc::CompileOptions& opts)
    {
        try
        {
            return mxslc::compile_to_string(source, opts);
        }
        catch (const std::exception& e)
        {
            rethrow_as_js_error(e, "CompileError");
        }
    }

    // Decompile a MaterialX (MTLX) XML string to an SLX source string.
    std::string decompile_mtlx_to_slx(const std::string& source)
    {
        try
        {
            return mxslc::decompile::decompile_to_string(source);
        }
        catch (const std::exception& e)
        {
            rethrow_as_js_error(e, "Error");
        }
    }

    ems::val get_keywords()
    {
        return ems::val::array(mxslc::reflection::get_keywords());
    }

    ems::val to_js_value(const mxslc::Primitive& primitive)
    {
        return primitive.visit([](const auto& v) -> ems::val {
            IF_VISITED_TYPE_IS(std::monostate)
            {
                return ems::val::null();
            }
            else IF_VISITED_TYPE_IS(fs::path)
            {
                return ems::val{v.string()};
            }
            else if constexpr (std::is_base_of_v<mx::VectorBase, VISITED_TYPE>)
            {
                return ems::val::array(v.begin(), v.end());
            }
            else if constexpr (std::is_base_of_v<mx::MatrixBase, VISITED_TYPE>)
            {
                ems::val rows = ems::val::array();
                for (const auto& row : v)
                    rows.call<void>("push", ems::val::array(row.begin(), row.end()));
                return rows;
            }
            else
            {
                return ems::val{v};
            }
        });
    }

    ems::val to_js_value(const mxslc::runtime::VarPtr& var)
    {
        if (not var->is_compile_time())
            return ems::val::null();
        if (var->has_value())
            return to_js_value(var->compile_time_value());

        ems::val children = ems::val::array();
        for (const mxslc::runtime::VarPtr& child : var->children())
            children.call<void>("push", to_js_value(child));
        return children;
    }

    ems::val to_js_object(const mxslc::reflection::GlobalInfo& global)
    {
        ems::val object = ems::val::object();
        object.set("name", global.name);
        object.set("type", global.type->to_string());
        object.set("defaultValue", to_js_value(global.default_value));
        return object;
    }

    ems::val to_js_object(const mxslc::reflection::Reflection& reflection)
    {
        ems::val globals = ems::val::array();
        for (const mxslc::reflection::GlobalInfo& global : reflection.globals())
            globals.call<void>("push", to_js_object(global));

        ems::val object = ems::val::object();
        object.set("globals", globals);
        object.set("typeNames", ems::val::array(reflection.type_names()));
        object.set("functionNames", ems::val::array(reflection.function_names()));
        return object;
    }

    template<typename... Args>
    ems::val reflect(const Args&... args)
    {
        try
        {
            return to_js_object(mxslc::reflection::reflect(args...));
        }
        catch (const std::exception& e)
        {
            rethrow_as_js_error(e, "CompileError");
        }
    }
}

EMSCRIPTEN_BINDINGS(mxslc)
{
    ems::enum_<mxslc::FunctionBehaviour>("FunctionBehaviour")
        .value("NodeDef", mxslc::FunctionBehaviour::NodeDef)
        .value("NodeGraph", mxslc::FunctionBehaviour::NodeGraph)
        .value("Inline", mxslc::FunctionBehaviour::Inline)
        .value("Comptime", mxslc::FunctionBehaviour::Comptime);

    ems::class_<mxslc::CompileOptions>("CompileOptions")
        .constructor<>()
        .property("version", &mxslc::CompileOptions::version)
        .property("reduceGraph", &mxslc::CompileOptions::reduce_graph)
        .property("errorOnMissingGlobals", &mxslc::CompileOptions::error_on_missing_globals)
        .property("errorOnUnusedGlobals", &mxslc::CompileOptions::error_on_unused_globals)
        .property("defaultFunctionBehaviour", &mxslc::CompileOptions::default_function_behaviour)
        // In-memory sources resolved by #include / #library, plus the
        // file-system search directories used for everything else.
        .function("addSource", &mxslc::CompileOptions::add_source)
        .function("clearSources", &mxslc::CompileOptions::clear_sources)
        .function("addSearchDirectory", &add_search_directory)
        .function("clearSearchDirectories", &mxslc::CompileOptions::clear_search_directories)
        .function("searchDirectories", &get_search_directories);

    ems::function("compileSlxToMtlx", &compile_slx_to_mtlx);
    ems::function("decompileMtlxToSlx", &decompile_mtlx_to_slx);

    ems::function("reflect", &reflect<>);
    ems::function("reflect", &reflect<mxslc::CompileOptions>);
    ems::function("reflectFromString", &reflect<std::string>);
    ems::function("reflectFromString", &reflect<std::string, mxslc::CompileOptions>);
    ems::function("getKeywords", &get_keywords);

    ems::register_vector<std::string>("StringVector");
}
