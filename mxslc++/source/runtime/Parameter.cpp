//
// Created by jaket on 21/11/2025.
//

#include "runtime/Parameter.h"

#include "runtime/Scope.h"
#include "expressions/Expression.h"
#include "runtime/Type.h"
#include "runtime/utils/monomorphize.h"
#include "error_handling/errors/CompileError.h"
#include "runtime/variables/Variable.h"

namespace mxslc::runtime
{
    Parameter::Parameter(AttributeList attrs, ModifierList mods, TypePtr type, string name, ExprPtr expr, const size_t index, DebugInfo debug_info)
        : attrs_{std::move(attrs)},
        mods_{std::move(mods)},
        type_{std::move(type)},
        name_{std::move(name)},
        expr_{std::move(expr)},
        index_{index},
        debug_info_{std::move(debug_info)}
    {
        mods_.validate(
            TokenType::Const,
            TokenType::Comptime,
            TokenType::Mutable,
            TokenType::Ref,
            TokenType::Out,
            TokenType::Uniform
        );

        if (mods_.contains(TokenType::Ref) or mods_.contains(TokenType::Out))
            mods_.add(TokenType::Mutable);

        if (is_const() and is_mutable())
            throw compile_error(debug_info_, "A parameter cannot be both const and mutable (ref and out parameters are mutable by default).");

        if (mods_.contains(TokenType::Ref) and mods_.contains(TokenType::Out))
            throw compile_error(debug_info_, "A parameter cannot be both ref and out.");

        if (is_uniform())
            attrs_.add(Attribute::Uniform);
    }

    Parameter Parameter::monomorphize(const TypePtr& template_type) const
    {
        auto [type, expr] = runtime_utils::monomorphize_all(template_type, type_, expr_);
        return Parameter{attrs_, mods_, std::move(type), name_, std::move(expr), index_, debug_info_};
    }

    void Parameter::init()
    {
        type_ = scope().resolve_type(type_);

        if (has_default_value())
        {
            expr_->init(type_);
            type_ = expr_->type();
        }
        else if (type_->is_auto())
        {
            throw compile_error(debug_info_, "A parameter with the type 'auto' must have an initializer.");
        }
    }

    VarPtr Parameter::evaluate() const
    {
        VarPtr value = expr_->evaluate();
        value->set_debug_info(debug_info_);
        if (not initial_value_)
            initial_value_ = value->copy();
        return value;
    }

    string Parameter::to_string() const
    {
        string mods_string = mods_.to_string();
        if (not mods_string.empty())
            mods_string += ' ';

        string default_value_string = has_default_value() ? expr_->to_string() : "";
        if (default_value_string.empty() or default_value_string == "null")
            default_value_string = "";
        else
            default_value_string = " = " + default_value_string;

        return mods_string + type_->to_string() + ' ' + name_ + default_value_string;
    }
}
