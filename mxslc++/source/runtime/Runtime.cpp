//
// Created by jaket on 17/04/2026.
//

#include "runtime/Runtime.h"

#include <cassert>

#include "CompileOptions.h"
#include "parse.h"
#include "scan.h"
#include "statements/Statement.h"
#include "runtime/Scope.h"
#include "runtime/variables/Variable.h"
#include "utils/load_mtlx.h"
#include "error_handling/errors/InternalError.h"
#include "error_handling/errors/CompileError.h"
#include "runtime/Function.h"
#include "runtime/interface.h"
#include "utils/io_utils.h"
#include "utils/Logger.h"

namespace mxslc::runtime
{
    using container_utils::contains;

    unique_ptr<Runtime> Runtime::instance_ = nullptr;

    Runtime::Runtime(CompileOptions opts) : opts_{std::move(opts)}
    {
        scope_ = create_scope("mtlx_stdlib");
        scope_->set_graph(serializer_.document(), nullptr);
        serializer_.set_version(opts_.version);
        serializer_.set_reduce_graph(opts_.reduce_graph);
    }

    Runtime& Runtime::create(CompileOptions opts)
    {
        instance_ = std::make_unique<Runtime>(std::move(opts));
        instance_->add_materialx_library();
        instance_->enter_scope("mxsl_stdlib");
        instance_->add_slx_library();
        instance_->enter_scope("global");
        instance_->add_user_libraries();
        return *instance_;
    }

    Scope& Runtime::scope()
    {
        if (scope_ == nullptr)
            throw InternalError{"Scope is not available."};
        return *scope_;
    }

    Runtime& Runtime::get()
    {
        if (instance_ == nullptr)
            throw InternalError{"Runtime not created."};
        return *instance_;
    }

    void Runtime::enter_scope(string name)
    {
        scope_ = create_scope(std::move(name), std::move(scope_));
    }

    void Runtime::enter_scope(FuncPtr func)
    {
        scope_ = create_scope(func->name(), std::move(scope_));
        scope_->set_function(std::move(func));
    }

    void Runtime::exit_scope(const string& name)
    {
        assert(scope_ != nullptr);
        if (not name.empty())
            assert(scope_->name() == name);

        scope_ = scope_->exit();
    }

    VarPtr Runtime::global(const string& name) const
    {
        if (opts_.has_global(name))
            return opts_.get_global(name)->copy();
        if (opts_.error_on_missing_globals)
            throw runtime_error("No value was passed to the compiler for the global variable '" + name + "'.");
        return nullptr;
    }

    void Runtime::finalise()
    {
        // finalise serializer
        serializer_.finalise();

        // collect reflection info if enabled (must be done before exiting global scope)
        if (opts_.reflection_enabled())
            reflection_.collect_info();

        // exit scopes
        exit_scope("global");
        exit_scope("mxsl_stdlib");
        exit_scope("mtlx_stdlib");

        // check for any unused globals
        check_unused_globals();
    }

    void Runtime::add_materialx_library()
    {
        mtlx_lib_ = load_materialx_library(opts_.version, opts_.search_directories());
        add_library_to_scope(mtlx_lib_);

        Logger::debug("Loaded MaterialX version " + opts_.version + " libraries.");
    }

    void Runtime::add_slx_library() const
    {
        // find source file
        const fs::path path = io_utils::search(opts_.search_directories(), "libraries/stdlib.mxsl");

        // scan source file
        vector<Token> tokens = scan_file(path);

        // set debug info flag
        for (Token& token : tokens)
            token.debug_info().set_is_stdlib();

        // parse tokens
        const vector<StmtPtr> stmts = parse(std::move(tokens));

        // execute statements
        for (const StmtPtr& stmt : stmts)
            stmt->execute();
    }

    void Runtime::add_user_libraries() const
    {
        for (const fs::path& path : opts_.libraries())
        {
            const SourceRef source = opts_.resolve_source(path);
            if (source.is_in_memory())
                add_library_to_scope(*source.contents);
            else
                add_library_to_scope(source.path);
        }
    }

    void Runtime::check_unused_globals() const
    {
        if (not opts_.error_on_unused_globals)
            return;

        vector<string> unused_globals;
        for (const auto& [name, value] : opts_.globals())
        {
            bool used = false;
            for (const reflection::GlobalInfo& global_info : reflection_.globals())
            {
                if (global_info.name == name)
                    used = true;
            }

            if (not used)
                unused_globals.push_back(name);
        }

        if (not unused_globals.empty())
            throw runtime_error("Values for the following global variables were passed to the compiler, but were not used: " + Stringable::join(unused_globals, ", ") + ".");
    }
}
