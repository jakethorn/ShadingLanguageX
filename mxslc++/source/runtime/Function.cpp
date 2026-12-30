//
// Created by jaket on 16/04/2026.
//

#include "runtime/Function.h"

#include "utils/Logger.h"

#include <cassert>

#include "error_handling/errors/InternalError.h"
#include "error_handling/errors/CompileError.h"
#include "expressions/Expression.h"
#include "statements/Statement.h"
#include "runtime/Runtime.h"
#include "runtime/Scope.h"
#include "runtime/Type.h"
#include "runtime/variables/Variable.h"
#include "runtime/utils/type_cast.h"
#include "serialize/Serializer.h"
#include "statements/ReturnStatement.h"

namespace mxslc::runtime
{
    Function::Function(
        ModifierList mods,
        TypePtr return_type,
        string name,
        TypePtr template_type,
        ParameterList params,
        mx::NodeDefPtr node_def,
        DebugInfo debug_info
    ) : mods_{std::move(mods)},
        return_type_{std::move(return_type)},
        name_{std::move(name)},
        template_type_{std::move(template_type)},
        params_{std::move(params)},
        debug_info_{std::move(debug_info)}
    {
        set_node_def(std::move(node_def));
    }

    Function::Function(
        ModifierList mods,
        TypePtr return_type,
        string name,
        TypePtr template_type,
        optional<ParameterList> params,
        StmtPtr body,
        DebugInfo debug_info
    ) : mods_{std::move(mods)},
        return_type_{std::move(return_type)},
        name_{std::move(name)},
        template_type_{std::move(template_type)},
        params_{std::move(params).value_or(ParameterList{})},
        body_{std::move(body)},
        is_parameterless_{not params.has_value()},
        debug_info_{std::move(debug_info)}
    {
        // set default function behaviour if none are specified in functions modifier list
        const ModifierList behaviour_mods = mods_.only(TokenType::Nodedef, TokenType::Nodegraph, TokenType::Inline, TokenType::Comptime);
        const FunctionBehaviour behaviour{compile_options().default_function_behaviour};
        if (behaviour_mods.empty() and behaviour != FunctionBehaviour::NodeDef)
            mods_.add(behaviour_to_modifier(behaviour));

        mods_.validate(
            TokenType::Inline,
            TokenType::Nodegraph,
            TokenType::Nodedef,
            TokenType::Default,
            TokenType::Comptime,
            TokenType::Uniform
        );

        if (is_comptime() and is_nodegraph())
            throw compile_error("Function '" + name_ + "' cannot be both comptime and nodegraph.");

        if (is_comptime() and is_nodedef())
            throw compile_error("Function '" + name_ + "' cannot be both comptime and nodedef.");

        if (is_inline() and is_nodegraph())
            throw compile_error("Function '" + name_ + "' cannot be both inline and nodegraph.");

        if (is_inline() and is_nodedef())
            throw compile_error("Function '" + name_ + "' cannot be both inline and nodedef.");

        if (is_nodegraph() and is_nodedef())
            throw compile_error("Function '" + name_ + "' cannot be both nodegraph and nodedef.");

        if (is_void() and is_parameterless())
            throw compile_error("Parameterless function '" + name_ + "' cannot have the return type 'void'.");

        if (is_nodegraph())
        {
            for (const Parameter& param : params_)
            {
                if (param.is_in() and not param.has_default_value())
                    throw compile_error("Nodegraph function parameter '" + param.name() + "' must have a default value.");
            }
        }

        if (is_uniform() and not is_nodedef())
            Logger::warning("Uniform modifier only applies to nodedef functions. Ignoring for function '" + name_ + "'.");

        if (is_nodegraph() or is_nodedef())
        {
            for (const Parameter& param : params_)
            {
                if (param.type()->is_tuple())
                    throw compile_error(param.type()->to_string() + " cannot be used as a parameter type here. You can either:\n    specify the length of the array as part of the type (e.g., `float[3]` instead of `float[]`), or\n    mark the function as either [[inline]] or [[comptime]].");
            }
        }
    }

    Function::~Function() = default;

    bool Function::is_void() const
    {
        return return_type_->is_void();
    }

    size_t Function::min_arity() const
    {
        size_t arity = 0;
        for (const Parameter& param : params_)
        {
            if (not param.has_default_value())
                ++arity;
        }

        return arity;
    }

    void Function::set_node_def(mx::NodeDefPtr node_def)
    {
        assert(node_def_ == nullptr);
        assert(not is_parameterless_);
        node_def_ = std::move(node_def);
    }

    void Function::set_node_graph(mx::NodeGraphPtr node_graph)
    {
        assert(node_graph_ == nullptr);
        node_graph_ = std::move(node_graph);
    }

    vector<string> Function::output_names() const
    {
        if (is_defined())
            return {};

        vector<string> names;
        names.reserve(node_def_->getOutputCount());
        for (const mx::OutputPtr& o : node_def_->getActiveOutputs())
            names.push_back(o->getName());
        return names;
    }

    void Function::init()
    {
        return_type_ = scope().resolve_type(return_type_);

        if (template_type_)
            template_type_ = scope().resolve_type(template_type_);

        params_.init();

        is_initialized_ = true;
    }

    VarPtr Function::invoke() const
    {
        if (parameterless_cache_)
            return parameterless_cache_;

        serializer().begin_comptime(is_comptime());

        VarPtr return_value = nullptr;
        try
        {
            body_->execute();
        }
        catch (const ReturnStatement::Branch& branch)
        {
            if (branch.return_value())
            {
                return_value = type_cast(return_type_, branch.return_value(), /*force*/true);
                if (is_parameterless_)
                    parameterless_cache_ = return_value;
            }
        }

        serializer().end_comptime();

        if (return_value == nullptr and not is_void())
            throw runtime_error("Non-void function '" + name_ + "' did not return a value.");

        return return_value;
    }

    void Function::update_nonlocal_variables()
    {
        for (VarPtr& var : nonlocal_inputs_)
            var = scope().get_variable(var->name());
        for (VarPtr& var : nonlocal_outputs_)
            var = scope().get_variable(var->name());
    }

    void Function::set_class_type(weak_ptr<Type> type)
    {
        class_type_ = std::move(type);

        // invalid signature hash
        signature_hash_ = std::nullopt;
    }

    string Function::header() const
    {
        string mods_string = mods_.to_string();
        if (not mods_string.empty())
            mods_string += ' ';

        string result;
        result += mods_string;
        result += return_type_->to_string() + ' ';
        if (has_class_type())
            result += class_type()->to_string() + '.';
        result += name_;
        if (has_template_type())
            result += '<' + template_type_->to_string() + '>';
        if (not is_parameterless_)
        {
            result += '(';
            result += params_.to_string();
            result += ')';
        }
        return result;
    }

    string Function::signature() const
    {
        string result;
        result += return_type_->to_string() + ' ';
        if (has_class_type())
            result += class_type()->to_string() + '.';
        result += name_;
        result += '(';

        for (const Parameter& param : params_)
        {
            result += param.type()->to_string();

            if (param.index()+1 < params_.size())
                result += ", ";
        }

        result += ')';
        return result;
    }

    size_t Function::signature_hash() const
    {
        if (not signature_hash_)
            signature_hash_ = std::hash<std::string>{}(signature());
        return *signature_hash_;
    }

    string Function::to_string() const
    {
        string result = header();
        if (is_defined())
            result += '\n' + body_->to_string();
        else
            result += ';';
        return result;
    }

    TokenType::Enum Function::behaviour_to_modifier(const FunctionBehaviour behaviour) const
    {
        switch (behaviour)
        {
            case FunctionBehaviour::NodeDef: return TokenType::Nodedef;
            case FunctionBehaviour::NodeGraph: return TokenType::Nodegraph;
            case FunctionBehaviour::Inline: return TokenType::Inline;
            case FunctionBehaviour::Comptime: return TokenType::Comptime;
        }
        throw InternalError{debug_info_, "Unknown function behaviour."};
    }
}
