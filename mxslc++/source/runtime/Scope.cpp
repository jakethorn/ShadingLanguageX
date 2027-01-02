//
// Created by jaket on 03/12/2025.
//

#include "runtime/Scope.h"

#include <cassert>

#include "runtime/ArgumentList.h"
#include "runtime/Function.h"
#include "runtime/FunctionQuery.h"
#include "runtime/Type.h"
#include "runtime/variables/Variable.h"
#include "utils/container_utils.h"
#include "error_handling/error_messages.h"

namespace mxslc::runtime
{
    using container_utils::contains;
    using container_utils::extend;
    using container_utils::get_keys;

    Scope::Scope() : Scope{string{}, nullptr} { }
    Scope::Scope(string name) : Scope{std::move(name), nullptr} { }
    Scope::Scope(ScopePtr parent) : Scope{string{}, std::move(parent)} { }
    Scope::Scope(string name, ScopePtr parent) : name_{std::move(name)}, parent_{std::move(parent)}
    {
        if (parent_)
        {
            parent_->is_youngest_ = false;
            graph_ = parent_->graph_;
            graph_func_ = parent_->graph_func_;
        }
    }


    ScopePtr Scope::exit()
    {
        if (parent_)
        {
            parent_->is_youngest_ = true;
            return std::move(parent_);
        }
        else
        {
            return nullptr;
        }
    }


    pair<mx::NodeGraphPtr, FuncPtr> Scope::node_graph() const
    {
        const mx::NodeGraphPtr& node_graph = std::dynamic_pointer_cast<mx::NodeGraph>(graph_);
        assert(node_graph != nullptr);
        return {node_graph, graph_func_};
    }

    bool Scope::is_inline() const
    {
        if (parent_ == nullptr)
            return true;
        return graph_func_ == parent_->graph_func_;
    }

    bool Scope::is_inside_inline_function() const
    {
        for (const Scope* scope = this; scope; scope = scope->parent())
        {
            if (const FuncPtr func = scope->function())
                return func->is_inline();
        }
        return false;
    }

    void Scope::add_variable(string name, VarPtr var)
    {
        if (contains(variables_, name))
            throw variable_redefined_error(variables_[name]);

        var->set_name(name);
        var->defining_scope_ = this;
        variables_.emplace(std::move(name), std::move(var));
    }

    VarPtr Scope::get_variable(const string& name) const
    {
        if (contains(variables_, name))
            return variables_.at(name);
        if (parent_)
            return parent_->get_variable(name);
        throw variable_undefined_error(name);
    }

    vector<VarPtr> Scope::get_all_variables()
    {
        vector<VarPtr> vars;

        for (const auto& [name, var] : variables_)
            vars.push_back(var);

        if (parent_)
            extend(vars, parent_->get_all_variables());

        return vars;
    }

    bool Scope::has_variable(const string& name) const
    {
        return contains(variables_, name) or (parent_ and parent_->has_variable(name));
    }

    bool Scope::is_variable_local(const VarPtr& var) const
    {
        if (var->is_temporary())
            return true;
        if (var->defining_scope() == this)
            return true;
        if (parent_)
            return parent_->is_variable_local(var) and is_inline();
        throw variable_undefined_error(var);
    }

    bool Scope::is_variable_local(const string& name) const
    {
        return is_variable_local(get_variable(name));
    }

    void Scope::add_function(FuncPtr func)
    {
        assert(func->is_initialized());
        func->defining_scope_ = this;

        vector<FuncPtr>& fs = functions_[func->name()];
        for (const FuncPtr& f : fs)
        {
            if (f->signature_hash() == func->signature_hash())
                throw function_redefined_error(f);
        }

        fs.push_back(std::move(func));
    }

    FuncPtr Scope::get_function(const FunctionQuery& query) const
    {
        FuncPtr func;
        const auto it = functions_.find(*query.name);
        if (it != functions_.end())
            func = query.get_match(it->second, /*throw_on_fail*/false);

        if (func)
            return func;
        if (parent_)
            return parent_->get_function(query);
        return nullptr;
    }

    vector<FuncPtr> Scope::get_functions(const FunctionQuery& query) const
    {
        vector<FuncPtr> funcs;
        const auto it = functions_.find(*query.name);
        if (it != functions_.end())
            funcs = query.get_matches(it->second);

        if (not funcs.empty())
            return funcs;
        if (parent_)
            return parent_->get_functions(query);
        return funcs;
    }

    bool Scope::has_function(const FuncPtr& func) const
    {
        const auto it = functions_.find(func->name());
        if (it != functions_.end() and contains(it->second, func))
            return true;
        return parent_ and parent_->has_function(func);
    }

    bool Scope::has_function(const FunctionQuery& query) const
    {
        return not get_functions(query).empty();
    }

    void Scope::add_type(TypePtr type)
    {
        assert(type->has_name());

        if (contains(types_, type->name()))
            throw type_redefined_error(types_[type->name()]);

        resolve_fields(type);
        type->set_resolved();
        type->defining_scope_ = this;

        types_.emplace(type->name(), std::move(type));
    }

    void Scope::add_alias(const string& name, TypePtr type)
    {
        if (contains(types_, name))
            throw type_redefined_error(name);

        type = resolve_type(type);
        types_.emplace(name, type);
    }

    bool Scope::has_type(const string& name) const
    {
        if (contains(types_, name))
            return true;
        if (parent_)
            return parent_->has_type(name);
        return false;
    }

    TypePtr Scope::resolve_type(const TypePtr& type) const
    {
        if (type->is_void())
            return Type::Void;

        if (type->is_auto())
            return Type::Auto;

        if (type->is_tuple())
        {
            resolve_template_type(type);
            type->set_resolved();
            return type;
        }

        if (type->has_name())
        {
            return get_type(type->name());
        }
        else
        {
            resolve_fields(type);
            resolve_template_type(type);
            type->set_resolved();
            return type;
        }
    }

    TypePtr Scope::get_type(const string& name) const
    {
        if (contains(types_, name))
            return types_.at(name);
        if (parent_)
            return parent_->get_type(name);
        throw type_undefined_error(name);
    }

    vector<reflection::FunctionInfo> Scope::get_all_functions() const
    {
        vector<reflection::FunctionInfo> functions;
        functions.reserve(functions_.size());
        for (const auto& [name, _] : functions_)
            functions.push_back(reflection::FunctionInfo{name, name_});

        if (parent_)
            extend(functions, parent_->get_all_functions());

        return functions;
    }

    vector<reflection::TypeInfo> Scope::get_all_types() const
    {
        vector<reflection::TypeInfo> types;
        types.reserve(types_.size());
        for (const auto& [name, _] : types_)
            types.push_back(reflection::TypeInfo{name, name_});

        if (parent_)
            extend(types, parent_->get_all_types());

        return types;
    }

    void Scope::resolve_template_type(const TypePtr& type) const
    {
        if (type->has_template_type())
            type->template_type_ = resolve_type(type->template_type_);
    }

    void Scope::resolve_fields(const TypePtr& type) const
    {
        for (Field& field : type->fields_)
            field.type_ = resolve_type(field.type_);
    }
}
