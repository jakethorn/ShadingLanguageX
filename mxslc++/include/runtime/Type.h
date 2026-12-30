//
// Created by jaket on 16/01/2026.
//

#ifndef MXSLC_TYPE_H
#define MXSLC_TYPE_H

#include <MaterialXCore/Node.h>

#include "runtime/Field.h"
#include "runtime/utils/TypeName.h"
#include "utils/EnableSharedFromThis.h"

namespace mxslc::type_utils
{
    class TypeAPI;
}

namespace mxslc::runtime
{
    using runtime_utils::TypeName;
    using runtime_utils::Monomorphizable;

    class Type : public EnableSharedFromThis<Type>, public Monomorphizable<TypePtr>, public Stringable
    {
        friend class type_utils::TypeAPI;
        friend class Scope;

    public:
        explicit Type(string name, DebugInfo debug_info = {});
        explicit Type(vector<Field> fields);
        explicit Type(const vector<TypePtr>& field_types);
        Type(string name, vector<Field> fields);
        Type(string name, vector<Field> fields, vector<weak_ptr<Function>> methods);
        Type(string name, TypePtr template_type);
        Type(string name, vector<Field> fields, TypePtr template_type);
        Type(const TypePtr& field_type, size_t field_count);

        bool has_name() const { return not name_.empty(); }
        const string& name() const { return name_; }

        bool has_template_type() const { return template_type_ != nullptr; }
        const TypePtr& template_type() const { return template_type_; }

        TypePtr monomorphize(const TypePtr& template_type) const override;

        void add_field(Field field);
        size_t field_count() const { return fields_.size(); }
        bool has_fields() const { return field_count() > 0; }
        bool has_field(const string& name) const;
        const vector<Field>& fields() const { return fields_; }
        const Field& field(size_t index) const;
        const Field& field(const string& name) const;
        const string& field_name(const size_t index) const { return field(index).name(); }
        size_t field_index(const string& name) const;
        TypePtr field_type(const size_t index) const { return field(index).type(); }
        TypePtr field_type(const string& name) const { return field(name).type(); }

        void add_method(weak_ptr<Function> method);
        vector<FuncPtr> methods() const;

        const DebugInfo& debug_info() const { return debug_info_; }

        size_t component_count() const;

        template<typename T>
        bool is() const { return name_ == TypeName::of<T>(); }
        bool is_void() const { return name_ == TypeName::Void; }
        bool is_auto() const { return name_ == TypeName::Auto; }
        bool is_tuple() const { return name_ == TypeName::Tuple; }
        bool is_primitive() const { return has_name() and not is_tuple() and not has_fields(); }
        bool is_single() const { return TypeName::is_single(name_); }
        bool is_vector() const { return TypeName::is_vector(name_); }
        bool is_matrix() const { return TypeName::is_matrix(name_); }

        bool is_resolved() const { return is_resolved_; }

        bool is_compatible_with(const TypePtr& other) const;
        bool is_compatible_with(const vector<TypePtr>& types) const;
        bool equals(const ConstTypePtr& other, bool field_names = false) const;
        bool is_in(const vector<TypePtr>& types) const;

        Scope* defining_scope() const { return defining_scope_; }

        string to_string() const override;
        string full_str() const;

        bool operator==(const string& other) const { return name_ == other; }
        bool operator!=(const string& other) const { return not (*this == other); }

        static TypePtr Bool;
        static TypePtr Int;
        static TypePtr Float;
        static TypePtr String;
        static TypePtr Filename;
        static TypePtr Vec2;
        static TypePtr Vec3;
        static TypePtr Vec4;
        static TypePtr Color3;
        static TypePtr Color4;
        static TypePtr Mat3;
        static TypePtr Mat4;
        static TypePtr Void;
        static TypePtr Auto;

        template<typename T>
        static TypePtr of() { return resolve(TypeName::of<T>()); }
        static TypePtr of(const mx::NodeGraphPtr& node_graph);
        static TypePtr of(const mx::TypedElementPtr& value);
        static TypePtr tuple_of(TypePtr template_type);
        static vector<TypePtr> tuples_of(const vector<TypePtr>& template_types);
        static TypePtr unnamed_struct(TypePtr field_type, size_t field_count);
        static TypePtr unnamed_struct(const vector<TypePtr>& field_types);

    private:
        void set_resolved() { is_resolved_ = true; }
        static TypePtr resolve(const string& name);

        void validate() const;

        string name_;
        vector<Field> fields_;
        vector<weak_ptr<Function>> methods_;
        TypePtr template_type_;
        DebugInfo debug_info_;

        bool is_resolved_{false};
        Scope* defining_scope_{nullptr};
    };

    inline bool operator==(const TypePtr& type, const string& other)
    {
        if (type)
            return *type == other;
        return false;
    }

    inline bool operator!=(const TypePtr& type, const string& other)
    {
        return not (type == other);
    }
}

#endif //MXSLC_TYPE_H
