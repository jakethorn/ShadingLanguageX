//
// Created by jaket on 30/03/2026.
//

#include "statements/ForEachLoop.h"

#include "expressions/Expression.h"
#include "runtime/interface.h"
#include "runtime/Runtime.h"
#include "runtime/Type.h"
#include "runtime/Scope.h"
#include "runtime/variables/Variable.h"
#include "runtime/utils/monomorphize.h"
#include "statements/interface.h"

namespace mxslc::statements
{
    ForEachLoop::ForEachLoop(Token token, ModifierList mods, TypePtr type, string name, ExprPtr iter_expr, StmtPtr body)
        : Statement{std::move(token)},
        mods_{std::move(mods)},
        type_{std::move(type)},
        name_{std::move(name)},
        iter_expr_{std::move(iter_expr)},
        body_{std::move(body)}
    {

    }

    StmtPtr ForEachLoop::monomorphize(const TypePtr& template_type) const
    {
        auto&& [type, iter_expr, body] = runtime_utils::monomorphize_all(template_type, type_, iter_expr_, body_);
        return create_statement<ForEachLoop>(token_, mods_, std::move(type), name_, std::move(iter_expr), std::move(body));
    }

    void ForEachLoop::init()
    {
        type_ = scope().resolve_type(type_);
    }

    void ForEachLoop::execute_impl() const
    {
        iter_expr_->init(Type::tuple_of(type_));
        const VarPtr iter_value = iter_expr_->evaluate();

        // TODO just iterate over the single value instead of throwing an error
        if (iter_value->has_value())
            throw type_error("Value is not iterable.");

        for (size_t i = 0; i < iter_value->child_count(); i++)
        {
            VarPtr next_value = iter_value->child(i);
            if (not next_value->type()->is_compatible_with(type_))
                throw type_error("Field type does not match loop type (" + next_value->type()->to_string() + " != " + type_->to_string() + ").");

            runtime().enter_scope("loop");
            create_variable(mods_, type_, next_value)->add_to_scope(name_);
            body_->execute();
            runtime().exit_scope();
        }
    }

    string ForEachLoop::to_string() const
    {
        string mods_string = mods_.to_string();
        if (not mods_string.empty())
            mods_string += ' ';

        string result;
        result += mods_string;
        result += "for (";
        result += type_->to_string();
        result += ' ';
        result += name_;
        result += " from ";
        result += iter_expr_->to_string();
        result += ")\n";
        result += body_->to_string();
        return result;
    }
}
