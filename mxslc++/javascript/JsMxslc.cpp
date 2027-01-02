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

#include <cmath>
#include <exception>
#include <limits>
#include <stdexcept>

#include "compile.h"
#include "CompileOptions.h"
#include "decompile/decompile.h"
#include "error_handling/errors/AggregateError.h"
#include "preprocess/Macro.h"
#include "reflection/reflect.h"
#include "runtime/interface.h"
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

    bool is_js_array(const ems::val& value)
    {
        return ems::val::global("Array").call<bool>("isArray", value);
    }

    void collect_flat_floats(const ems::val& value, std::vector<float>& out)
    {
        if (!is_js_array(value))
            throw std::invalid_argument("Expected an array of numbers.");

        const unsigned int length = value["length"].as<unsigned int>();
        for (unsigned int i = 0; i < length; ++i)
        {
            const ems::val item = value[i];
            if (is_js_array(item))
            {
                collect_flat_floats(item, out);
            }
            else if (item.typeOf().as<std::string>() == "number")
            {
                out.push_back(item.as<float>());
            }
            else
            {
                throw std::invalid_argument("Expected numeric elements in vector or matrix array.");
            }
        }
    }

    std::vector<float> to_flat_floats(const ems::val& value, size_t expected_count, const std::string& type)
    {
        std::vector<float> floats;
        collect_flat_floats(value, floats);
        if (floats.size() != expected_count)
        {
            throw std::invalid_argument(
                "Type '" + type + "' expects " + std::to_string(expected_count) +
                " numbers, got " + std::to_string(floats.size()) + "."
            );
        }
        return floats;
    }

    mxslc::Primitive to_typed_primitive(const std::string& type, const ems::val& value)
    {
        if (type == "bool" || type == "boolean")
            return mxslc::Primitive{value.as<bool>()};
        if (type == "int" || type == "integer")
            return mxslc::Primitive{value.as<int>()};
        if (type == "float")
            return mxslc::Primitive{value.as<float>()};
        if (type == "string")
            return mxslc::Primitive{value.as<std::string>()};
        if (type == "filename")
            return mxslc::Primitive{fs::path{value.as<std::string>()}};
        if (type == "vec2" || type == "vector2")
        {
            const auto cs = to_flat_floats(value, 2, type);
            return mxslc::Primitive{mx::Vector2{cs.data(), cs.data() + cs.size()}};
        }
        if (type == "vec3" || type == "vector3")
        {
            const auto cs = to_flat_floats(value, 3, type);
            return mxslc::Primitive{mx::Vector3{cs.data(), cs.data() + cs.size()}};
        }
        if (type == "vec4" || type == "vector4")
        {
            const auto cs = to_flat_floats(value, 4, type);
            return mxslc::Primitive{mx::Vector4{cs.data(), cs.data() + cs.size()}};
        }
        if (type == "color3")
        {
            const auto cs = to_flat_floats(value, 3, type);
            return mxslc::Primitive{mx::Color3{cs.data(), cs.data() + cs.size()}};
        }
        if (type == "color4")
        {
            const auto cs = to_flat_floats(value, 4, type);
            return mxslc::Primitive{mx::Color4{cs.data(), cs.data() + cs.size()}};
        }
        if (type == "mat3" || type == "matrix33")
        {
            const auto cs = to_flat_floats(value, 9, type);
            return mxslc::Primitive{mx::Matrix33{cs.data(), cs.data() + cs.size()}};
        }
        if (type == "mat4" || type == "matrix44")
        {
            const auto cs = to_flat_floats(value, 16, type);
            return mxslc::Primitive{mx::Matrix44{cs.data(), cs.data() + cs.size()}};
        }

        throw std::invalid_argument("Unsupported global type: " + type + ".");
    }

    bool is_numeric_matrix(const ems::val& value, unsigned int dim)
    {
        if (!is_js_array(value) || value["length"].as<unsigned int>() != dim)
            return false;
        for (unsigned int r = 0; r < dim; ++r)
        {
            const ems::val row = value[r];
            if (!is_js_array(row) || row["length"].as<unsigned int>() != dim)
                return false;
            for (unsigned int c = 0; c < dim; ++c)
            {
                if (row[c].typeOf().as<std::string>() != "number")
                    return false;
            }
        }
        return true;
    }

    bool is_flat_numeric_array(const ems::val& value)
    {
        if (!is_js_array(value))
            return false;
        const unsigned int length = value["length"].as<unsigned int>();
        for (unsigned int i = 0; i < length; ++i)
        {
            if (value[i].typeOf().as<std::string>() != "number")
                return false;
        }
        return true;
    }

    mxslc::runtime::VarPtr to_cpp_variable(const ems::val& value)
    {
        if (value.isNull() || value.isUndefined())
            return mxslc::runtime::create_variable(mxslc::Primitive{});

        const std::string kind = value.typeOf().as<std::string>();
        if (kind == "boolean")
            return mxslc::runtime::create_variable(mxslc::Primitive{value.as<bool>()});
        if (kind == "number")
        {
            const double d = value.as<double>();
            if (std::isfinite(d) && std::floor(d) == d &&
                d >= static_cast<double>(std::numeric_limits<int>::min()) &&
                d <= static_cast<double>(std::numeric_limits<int>::max()))
            {
                return mxslc::runtime::create_variable(mxslc::Primitive{static_cast<int>(d)});
            }
            return mxslc::runtime::create_variable(mxslc::Primitive{static_cast<float>(d)});
        }
        if (kind == "string")
            return mxslc::runtime::create_variable(mxslc::Primitive{value.as<std::string>()});

        if (is_js_array(value))
        {
            if (is_numeric_matrix(value, 3))
            {
                const auto cs = to_flat_floats(value, 9, "matrix33");
                return mxslc::runtime::create_variable(mxslc::Primitive{mx::Matrix33{cs.data(), cs.data() + cs.size()}});
            }
            if (is_numeric_matrix(value, 4))
            {
                const auto cs = to_flat_floats(value, 16, "matrix44");
                return mxslc::runtime::create_variable(mxslc::Primitive{mx::Matrix44{cs.data(), cs.data() + cs.size()}});
            }
            if (is_flat_numeric_array(value))
            {
                const unsigned int length = value["length"].as<unsigned int>();
                if (length == 2)
                {
                    const auto cs = to_flat_floats(value, 2, "vector2");
                    return mxslc::runtime::create_variable(mxslc::Primitive{mx::Vector2{cs.data(), cs.data() + cs.size()}});
                }
                if (length == 3)
                {
                    const auto cs = to_flat_floats(value, 3, "vector3");
                    return mxslc::runtime::create_variable(mxslc::Primitive{mx::Vector3{cs.data(), cs.data() + cs.size()}});
                }
                if (length == 4)
                {
                    const auto cs = to_flat_floats(value, 4, "vector4");
                    return mxslc::runtime::create_variable(mxslc::Primitive{mx::Vector4{cs.data(), cs.data() + cs.size()}});
                }
            }

            const unsigned int length = value["length"].as<unsigned int>();
            std::vector<mxslc::runtime::VarPtr> children;
            children.reserve(length);
            for (unsigned int i = 0; i < length; ++i)
                children.push_back(to_cpp_variable(value[i]));
            return mxslc::runtime::create_variable(children);
        }

        throw std::invalid_argument("Unsupported JavaScript value for global (typeof '" + kind + "').");
    }

    std::string get_entry_function(const mxslc::CompileOptions& opts)
    {
        return opts.entry_function();
    }

    void set_entry_function(mxslc::CompileOptions& opts, const std::string& name)
    {
        opts.set_entry_function(name);
    }

    void add_macro_flag(mxslc::CompileOptions& opts, const std::string& name)
    {
        try
        {
            opts.add_macro(name);
        }
        catch (const std::exception& e)
        {
            rethrow_as_js_error(e, "CompileError");
        }
    }

    void add_macro_value(mxslc::CompileOptions& opts, const std::string& name, const std::string& body)
    {
        try
        {
            opts.add_macro(name, body);
        }
        catch (const std::exception& e)
        {
            rethrow_as_js_error(e, "CompileError");
        }
    }

    void add_global_inferred(mxslc::CompileOptions& opts, const std::string& name, const ems::val& value)
    {
        try
        {
            opts.add_global(name, to_cpp_variable(value));
        }
        catch (const std::exception& e)
        {
            rethrow_as_js_error(e, "Error");
        }
    }

    void add_global_typed(mxslc::CompileOptions& opts, const std::string& name, const std::string& type, const ems::val& value)
    {
        try
        {
            opts.add_global(name, to_typed_primitive(type, value));
        }
        catch (const std::exception& e)
        {
            rethrow_as_js_error(e, "Error");
        }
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

    ems::val to_js_object(const mxslc::reflection::TypeInfo& type)
    {
        ems::val object = ems::val::object();
        object.set("name", type.name);
        object.set("scope", type.scope);
        return object;
    }

    ems::val to_js_object(const mxslc::reflection::FunctionInfo& func)
    {
        ems::val object = ems::val::object();
        object.set("name", func.name);
        object.set("scope", func.scope);
        return object;
    }

    ems::val to_js_object(const mxslc::reflection::Reflection& reflection)
    {
        ems::val globals = ems::val::array();
        for (const mxslc::reflection::GlobalInfo& global : reflection.globals())
            globals.call<void>("push", to_js_object(global));

        ems::val types = ems::val::array();
        for (const mxslc::reflection::TypeInfo& type : reflection.types())
            types.call<void>("push", to_js_object(type));

        ems::val functions = ems::val::array();
        for (const mxslc::reflection::FunctionInfo& func : reflection.functions())
            functions.call<void>("push", to_js_object(func));

        ems::val object = ems::val::object();
        object.set("globals", globals);
        object.set("types", types);
        object.set("functions", functions);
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
        .property("validateGraph", &mxslc::CompileOptions::validate_graph)
        .property("decompileHints", &mxslc::CompileOptions::decompile_hints)
        .property("errorOnMissingGlobals", &mxslc::CompileOptions::error_on_missing_globals)
        .property("errorOnUnusedGlobals", &mxslc::CompileOptions::error_on_unused_globals)
        .property("defaultFunctionBehaviour", &mxslc::CompileOptions::default_function_behaviour)
        .property("entryFunction", &get_entry_function, &set_entry_function)
        // Preprocessor macros.
        .function("addMacro", &add_macro_flag)
        .function("addMacro", &add_macro_value)
        .function("removeMacro", &mxslc::CompileOptions::remove_macro)
        .function("clearMacros", &mxslc::CompileOptions::clear_macros)
        // Global variable values.
        .function("addGlobal", &add_global_inferred)
        .function("addGlobal", &add_global_typed)
        .function("clearGlobals", &mxslc::CompileOptions::clear_globals)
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
