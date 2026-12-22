//
// Created by jaket on 07/11/2025.
//

#ifndef FENNEC_PARAMETER_H
#define FENNEC_PARAMETER_H

#include "common.h"
#include "runtime/AttributeList.h"
#include "runtime/ModifierList.h"
#include "runtime/utils/monomorphize.h"
#include "runtime/utils/RuntimeAware.h"

namespace mxslc::runtime
{
    using runtime_utils::Monomorphizable;
    using runtime_utils::RuntimeAware;

    class Parameter : public Monomorphizable<Parameter>, public Stringable, protected RuntimeAware
    {
    public:
        Parameter(AttributeList attrs, ModifierList mods, TypePtr type, string name, ExprPtr expr, size_t index, DebugInfo debug_info = {});

        const AttributeList& attributes() const { return attrs_; }
        const ModifierList& modifiers() const { return mods_; }
        bool is_const() const { return mods_.contains(TokenType::Const); }
        bool is_comptime() const { return mods_.contains(TokenType::Comptime); }
        bool is_mutable() const { return mods_.contains(TokenType::Mutable); }
        bool is_in() const { return not mods_.contains(TokenType::Out); }
        bool is_out() const { return mods_.contains(TokenType::Ref) or mods_.contains(TokenType::Out); }
        bool is_uniform() const { return mods_.contains(TokenType::Uniform); }
        const TypePtr& type() const { return type_; }
        const string& name() const { return name_; }
        const ExprPtr& expression() const { return expr_; }
        size_t index() const { return index_; }
        const DebugInfo& debug_info() const { return debug_info_; }

        Parameter monomorphize(const TypePtr& template_type) const override;
        void init();

        bool has_default_value() const { return expr_ != nullptr; }
        VarPtr evaluate() const;
        VarPtr initial_value() const { return initial_value_; }

        string to_string() const override;

    private:
        AttributeList attrs_;
        ModifierList mods_;
        TypePtr type_;
        string name_;
        ExprPtr expr_;
        size_t index_;
        DebugInfo debug_info_;

        mutable VarPtr initial_value_;
    };
}

#endif //FENNEC_PARAMETER_H
