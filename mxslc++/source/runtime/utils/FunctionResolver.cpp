//
// Created by jaket on 27/06/2026.
//

#include "runtime/utils/FunctionResolver.h"

#include "errors/compile_errors/AmbiguousFunctionError.h"
#include "errors/compile_errors/RuntimeError.h"
#include "runtime/ArgumentList.h"
#include "runtime/Function.h"
#include "runtime/Scope.h"
#include "runtime/Type.h"
#include "utils/string_utils.h"

namespace mxslc::runtime_utils
{
    using container_utils::extend;

    FuncPtr resolve_function(FunctionQuery query)
    {
        ArgumentList args;
        return resolve_function(std::move(query), args);
    }

    FuncPtr resolve_function(FunctionQuery query, ArgumentList& args)
    {
        const TypePtr class_type = query.class_type ? *query.class_type : nullptr;
        return FunctionResolver{std::move(query), class_type, args}.resolve();
    }

    FuncPtr resolve_function(const vector<TypePtr>& types, const string& name, const TypePtr& template_type, ArgumentList& args, const bool& is_argumentless)
    {
        const FunctionQuery query{types, name, template_type, args, is_argumentless};
        return FunctionResolver{query, nullptr, args}.resolve();
    }

    FuncPtr resolve_method(const TypePtr& class_type, const vector<TypePtr>& types, const string& name, const TypePtr& template_type, ArgumentList& args, const bool& is_argumentless)
    {
        const FunctionQuery query{class_type, types, name, template_type, args, is_argumentless};
        return FunctionResolver{query, class_type, args}.resolve();
    }

    FuncPtr FunctionResolver::resolve() const
    {
        const Scope* scope_ = &scope();
        vector<FuncPtr> checked_funcs;
        while (scope_ != nullptr)
        {
            FuncPtr func = resolve(scope_, checked_funcs);
            if (func != nullptr)
                return func;
        }

        if (checked_funcs.empty())
        {
            FunctionQuery simple_query;
            if (query_.class_type) simple_query.class_type = query_.class_type;
            if (query_.name) simple_query.name = query_.name;

            checked_funcs = scope().get_functions(simple_query);
        }

        if (underlying_errors_.empty())
            throw AmbiguousFunctionError{query_, checked_funcs};
        else
            throw AmbiguousFunctionError{underlying_errors_[0]};
    }

    FuncPtr FunctionResolver::resolve(const Scope*& scope, vector<FuncPtr>& checked_funcs) const
    {
        reset_arguments();

        size_t init_count = 0;
        while (init_count < args_.size())
        {
            const size_t last_init_count = init_count;

            vector<FuncPtr> funcs = scope->get_functions(query_);
            if (funcs.empty())
            {
                scope = nullptr;
                return nullptr;
            }

            init_count = init_arguments(funcs);

            if (last_init_count == init_count)
            {
                FuncPtr default_func = get_default_function(funcs);
                if (default_func)
                    init_count = init_arguments(default_func);

                if (init_count < args_.size())
                {
                    scope = funcs[0]->defining_scope()->parent();
                    extend(checked_funcs, std::move(funcs));
                    return nullptr;
                }
            }
        }

        FuncPtr func = scope->get_function(query_);
        perform_implicit_casts(func);

        scope = nullptr;
        return func;
    }

    void FunctionResolver::reset_arguments() const
    {
        for (const Argument& arg : args_)
            arg.reset();
    }

    size_t FunctionResolver::init_arguments(const FuncPtr& func) const
    {
        return init_arguments(vector{func});
    }

    namespace
    {
        bool is_function_resolution_error(const CompileError& error)
        {
            return error.category() == "Function resolution error";
        }
    }

    size_t FunctionResolver::init_arguments(const vector<FuncPtr>& funcs) const
    {
        size_t initialized_arg_count = 0;

        for (Argument& arg : args_)
        {
            vector<TypePtr> target_types = get_parameter_types(funcs, arg);

            if (arg.is_initialized() or arg.try_init(target_types))
                initialized_arg_count++;

            if (arg.has_error() and is_function_resolution_error(arg.error()))
                underlying_errors_.emplace_back(arg.error().message());
        }

        return initialized_arg_count;
    }

    vector<TypePtr> FunctionResolver::get_parameter_types(const vector<FuncPtr>& funcs, const Argument& arg) const
    {
        vector<TypePtr> types;

        for (const FuncPtr& func : funcs)
        {
            const TypePtr& type = func->parameters()[arg].type();
            if (not type->is_in(types))
                types.push_back(type);
        }

        return types;
    }

    FuncPtr FunctionResolver::get_default_function(const vector<FuncPtr>& funcs) const
    {
        vector<FuncPtr> default_funcs;
        for (const FuncPtr& func : funcs)
        {
            if (func->is_default())
                default_funcs.push_back(func);
        }

        if (default_funcs.empty())
            return nullptr;
        if (default_funcs.size() == 1)
            return default_funcs.front();
        throw RuntimeError{"More than one default function found during function resolution."};
    }

    void FunctionResolver::perform_implicit_casts(const FuncPtr& func) const
    {
        if (func != nullptr)
        {
            for (const Argument& arg : args_)
            {
                const TypePtr arg_type = arg.type();
                const TypePtr param_type = func->parameters()[arg].type();

                if (not arg_type->equals(param_type))
                {
                    arg.reset();
                    arg.init(param_type);
                }
            }
        }
    }
}
