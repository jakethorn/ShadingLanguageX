//
// Created by jaket on 16/04/2026.
//

#include "runtime/variables/Variable.h"

#include <cassert>

#include "errors/error_messages.h"
#include "runtime/interface.h"
#include "runtime/Scope.h"
#include "runtime/Type.h"
#include "serialize/Serializer.h"
#include "serialize/values/interface.h"
#include "errors/compile_errors/CompileError.h"
#include "errors/compile_errors/RuntimeError.h"
#include "errors/compile_errors/ValueError.h"
#include "serialize/node_name_utils.h"
#include "serialize/name_prefix_utils.h"
#include "serialize/values/CompileTimeValue.h"
#include "serialize/values/NullValue.h"
#include "serialize/values/DefaultGeomPropValue.h"

namespace mxslc::runtime
{
    Variable::Variable(ModifierList mods, TypePtr type) : type_{std::move(type)}
    {
        set_modifiers(std::move(mods));
    }

    bool Variable::is_comptime() const
    {
        if (mods_.contains(TokenType::Comptime))
            return true;
        if (has_parent())
            return parent()->is_comptime();
        return false;
    }

    bool Variable::is_const() const
    {
        return mods_.contains(TokenType::Const);
    }

    bool Variable::is_mutable() const
    {
        return mods_.contains(TokenType::Mutable);
    }

    bool Variable::is_uniform() const
    {
        return mods_.contains(TokenType::Uniform);
    }

    const ModifierList& Variable::modifiers() const
    {
        return mods_;
    }

    void Variable::set_modifiers(ModifierList mods)
    {
        mods_ = std::move(mods);
        mods_.validate(TokenType::Const, TokenType::Mutable, TokenType::Comptime, TokenType::Uniform);
        if (is_const() and is_mutable())
            throw CompileError{"A variable cannot be both const and mutable."};
        if (mods_.contains(TokenType::Comptime) and mods_.contains(TokenType::Geomprop))
            throw CompileError{"A variable cannot be both comptime and geomprop."};
    }

    const TypePtr& Variable::type() const
    {
        return type_;
    }

    const string& Variable::name() const
    {
        return name_;
    }

    void Variable::set_debug_info(const DebugInfo& debug_info)
    {
        if (debug_info_.path() == nullptr and debug_info_.line() == 0)
            debug_info_ = debug_info;
    }

    void Variable::set_name(string name)
    {
        name_ = std::move(name);
        for (size_t i = 0; i < children_.size(); ++i)
        {
            children_[i]->set_name(name_, i);
        }
    }

    void Variable::set_name(const string& parent_name, const size_t index)
    {
        name_ = with_prefix(parent_name, index);
        for (size_t i = 0; i < children_.size(); ++i)
        {
            children_[i]->set_name(name_, i);
        }
    }

    bool Variable::is_assignable() const
    {
        if (not is_initialized_)
            return true;
        if (is_const())
            return false;
        if (has_parent() and parent()->is_const())
            return false;
        if (is_mutable())
            return true;
        if (has_parent() and parent()->is_mutable())
            return true;
        return false;
    }

    bool Variable::is_temporary() const
    {
        return defining_scope() == nullptr;
    }

    bool Variable::is_local()
    {
        return scope().is_variable_local(shared_from_this());
    }

    bool Variable::has_parent() const
    {
        return parent_.lock() != nullptr;
    }

    VarPtr Variable::parent() const
    {
        return parent_.lock();
    }

    VarPtr Variable::oldest_ancestor()
    {
        if (has_parent())
            return parent()->oldest_ancestor();
        else
            return shared_from_this();
    }

    size_t Variable::child_count() const
    {
        return children_.size();
    }

    bool Variable::has_children() const
    {
        return not children_.empty();
    }

    const vector<VarPtr>& Variable::children() const
    {
        return children_;
    }

    VarPtr Variable::child(const size_t index)
    {
        if (index >= children_.size())
            throw out_of_range_error(index, children_.size());

        return children_.at(index);
    }

    VarPtr Variable::child(const string& field_name)
    {
        return child(type_->field_index(field_name));
    }

    bool Variable::has_value() const
    {
        return value_impl() != nullptr;
    }

    ValuePtr Variable::value()
    {
        if (is_temporary() or is_local())
        {
            return value_impl();
        }
        else
        {
            return serializer().write_node_def_graph_input(shared_from_this());
        }
    }

    ValuePtr Variable::raw_value() const
    {
        return value_impl();
    }

    VarPtr Variable::copy()
    {
        return create_variable(shared_from_this());
    }

    void Variable::copy(const VarPtr& other)
    {
        if (is_initialized_)
        {
            if (is_temporary())
                throw RuntimeError{"A value cannot be assigned to a temporary variable."};
            if (not is_assignable())
                throw RuntimeError{"A value cannot be assigned to a non-mutable variable: " + signature() + "\nUse the mutable modifier if you want to change a variable after its definition."};
        }

        if (other->has_value())
        {
            copy_value(other->value());
        }
        else
        {
            copy_children(other->children_);
        }
    }

    bool Variable::equals(const VarPtr& other) const
    {
        if (has_value() != other->has_value())
            return false;

        if (has_value())
        {
            return value_impl()->equals(other->value_impl());
        }
        else
        {
            if (child_count() != other->child_count())
                return false;

            for (size_t i = 0; i < child_count(); i++)
            {
                if (not children_[i]->equals(other->children_[i]))
                    return false;
            }

            return true;
        }
    }

    void Variable::uninitialize()
    {
        is_initialized_ = false;
        for (const VarPtr& child : children_)
        {
            child->uninitialize();
        }
    }

    Scope* Variable::defining_scope() const
    {
        if (has_parent())
            return parent()->defining_scope();
        return defining_scope_;
    }

    void Variable::add_to_scope(string name)
    {
        scope().add_variable(name, shared_from_this());
        // the definition of the variable names the nodes of its value after it, unlike the variables that are added
        // to a scope to access the ports of a node, see PortAccessor
        name_nodes(shared_from_this());

        if (name == "this")
        {
            // also bring in children
            for (size_t i = 0; i < child_count(); ++i)
            {
                const string& child_name = type()->field_name(i);
                if (scope().has_variable(child_name))
                    continue;
                child(i)->add_to_scope(child_name);
            }
        }
    }

    namespace
    {
        bool is_value_compile_time(const ValuePtr& value)
        {
            return cast_value<CompileTimeValue>(value) != nullptr or cast_value<NullValue>(value) != nullptr;
        }
    }

    bool Variable::is_compile_time() const
    {
        if (has_value())
        {
            return is_value_compile_time(value_impl());
        }
        else
        {
            for (const VarPtr& child : children_)
            {
                if (not child->is_compile_time())
                    return false;
            }
            return true;
        }
    }

    bool Variable::is_default_geomprop() const
    {
        return has_value() and cast_value<DefaultGeomPropValue>(value_impl()) != nullptr;
    }

    Primitive Variable::compile_time_value() const
    {
        if (const CompileTimeValuePtr& value = cast_value<CompileTimeValue>(value_impl()))
            return value->get();
        if (const NullValuePtr& value = cast_value<NullValue>(value_impl()))
            return Primitive{};
        throw ValueError{"You are trying to use a value that is not known at compile-time (e.g. position()) as part of a compile-time operation (e.g. the condition of an if-statement)."};
    }

    void Variable::set_is_external()
    {
        is_external_ = true;
        for (const VarPtr& child : children_)
            child->set_is_external();
    }

    string Variable::signature() const
    {
        return (not mods_.empty() ? mods_.to_string() + " " : "") + type_->to_string() + " " + name_;
    }

    string Variable::to_string() const
    {
        if (has_value())
        {
            return value_impl()->to_string();
        }
        else
        {
            string result = "{";
            for (size_t i = 0; i < children_.size(); ++i)
            {
                const string field_name = type_->field(i).has_name() ? type_->field_name(i) : "field_" + std::to_string(i);
                const VarPtr& child = children_[i];
                result += "\n\t" + field_name + ": " + child->to_string();
            }
            return result + "\n}";
        }
    }

    void Variable::copy_value(ValuePtr value)
    {
        if (is_comptime() and not is_value_compile_time(value))
            throw ValueError{"A non compile-time value cannot be assigned to a comptime variable."};

        if (is_temporary() or is_local())
        {
            copy_value_impl(std::move(value));
        }
        else
        {
            serializer().write_node_def_graph_output(shared_from_this(), value);
        }

        is_initialized_ = true;
    }

    void Variable::copy_children(const vector<VarPtr>& children)
    {
        if (is_initialized_)
        {
            assert(children.size() == children_.size());

            for (size_t i = 0; i < children.size(); ++i)
                children_[i]->copy(children[i]);
        }
        else
        {
            children_.clear();
            for (size_t i = 0; i < children.size(); ++i)
            {
                VarPtr child = create_variable(type_->field(i).modifiers(), type_->field_type(i), children[i]);
                child->parent_ = weak_from_this();
                children_.push_back(child);
                if (not name_.empty())
                {
                    child->set_name(with_prefix(name_, i));
                    // the first value of a field names its nodes, like the definition of a variable, see add_to_scope
                    name_nodes(child);
                }
            }

            is_initialized_ = true;
        }
    }
}
