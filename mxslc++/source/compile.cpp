//
// Created by jaket on 02/01/2026.
//

#include <MaterialXFormat/XmlIo.h>

#include <utility>

#include "compile.h"

#include "common.h"
#include "CompileOptions.h"
#include "parse.h"
#include "scan.h"
#include "Token.h"
#include "debug/Debugger.h"
#include "runtime/Runtime.h"
#include "statements/Statement.h"
#include "utils/io_utils.h"
#include "error_handling/ErrorReporter.h"
#include "error_handling/errors/ConfigurationError.h"
#include "preprocess/preprocess.h"
#include "runtime/utils/invoke.h"

namespace mxslc
{
    using debug::Debugger;

    namespace
    {
        fs::path get_destination_path(const fs::path& src_path, const CompileOptions& opts = {})
        {
            if (opts.output_file)
                return *opts.output_file;
            fs::path dst_path = src_path;
            dst_path.replace_extension(".mtlx");
            return dst_path;
        }

        void invoke_entry_function()
        {
            const CompileOptions& opts = Runtime::get().compile_options();
            if (opts.has_entry_function())
                runtime_utils::invoke_function(opts.entry_function(), opts.entry_function_arguments());
        }

        Runtime& compile(const string& source, const optional<fs::path>& src_path, CompileOptions opts)
        {
            // clear errors before next compile
            ErrorReporter::clear();

            // add default compile options
            opts.add_default_search_directories();
            opts.add_default_includes();

            // scan and preprocess tokens
            vector<Token> tokens = scan_string(source, src_path);
            preprocess::preprocess(tokens, src_path, opts);

            // create runtime
            Runtime& runtime = Runtime::create(std::move(opts));

            // parse and execute statements
            const vector<StmtPtr> stmts = parse(std::move(tokens));
            for (const StmtPtr& stmt : stmts)
                stmt->execute();

            // invoke entry function if there is one
            invoke_entry_function();

            // finalise runtime
            runtime.finalise();

            return runtime;
        }
    }

    Runtime& compile(const fs::path& src_path)
    {
        return compile(io_utils::read_file(src_path), src_path, {});
    }

    Runtime& compile(const fs::path& src_path, const CompileOptions& opts)
    {
        return compile(io_utils::read_file(src_path), src_path, opts);
    }

    Runtime& compile(const string& source)
    {
        return compile(source, std::nullopt, {});
    }

    Runtime& compile(const string& source, const CompileOptions& opts)
    {
        return compile(source, std::nullopt, opts);
    }

    mx::DocumentPtr compile_to_document(const fs::path& src_path)
    {
        return compile(src_path).serializer().document();
    }

    mx::DocumentPtr compile_to_document(const fs::path& src_path, const CompileOptions& opts)
    {
        return compile(src_path, opts).serializer().document();
    }

    mx::DocumentPtr compile_to_document(const string& source)
    {
        return compile(source).serializer().document();
    }

    mx::DocumentPtr compile_to_document(const string& source, const CompileOptions& opts)
    {
        return compile(source, opts).serializer().document();
    }

    std::string compile_to_string(const fs::path& src_path)
    {
        return compile(src_path).serializer().xml();
    }

    std::string compile_to_string(const fs::path& src_path, const CompileOptions& opts)
    {
        return compile(src_path, opts).serializer().xml();
    }

    std::string compile_to_string(const string& source)
    {
        return compile(source).serializer().xml();
    }

    std::string compile_to_string(const string& source, const CompileOptions& opts)
    {
        return compile(source, opts).serializer().xml();
    }

    fs::path compile_to_file(const fs::path& src_path)
    {
        fs::path dst_path = get_destination_path(src_path);
        const string mtlx = compile_to_string(src_path);
        io_utils::save_file(dst_path, mtlx);
        return dst_path;
    }

    fs::path compile_to_file(const fs::path& src_path, const CompileOptions& opts)
    {
        fs::path dst_path = get_destination_path(src_path, opts);
        const string mtlx = compile_to_string(src_path, opts);
        io_utils::save_file(dst_path, mtlx);
        return dst_path;
    }

    fs::path compile_to_file(const fs::path& src_path, const fs::path& dst_path)
    {
        const string mtlx = compile_to_string(src_path);
        io_utils::save_file(dst_path, mtlx);
        return dst_path;
    }

    fs::path compile_to_file(const string& source, const CompileOptions& opts)
    {
        if (not opts.output_file)
            throw ConfigurationError{"Please specify output file using CompileOptions.output_file."};
        const string mtlx = compile_to_string(source, opts);
        io_utils::save_file(*opts.output_file, mtlx);
        return *opts.output_file;
    }

    fs::path compile_to_file(const string& source, const fs::path& dst_path)
    {
        const string mtlx = compile_to_string(source);
        io_utils::save_file(dst_path, mtlx);
        return dst_path;
    }
}
