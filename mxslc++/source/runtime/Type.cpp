//
// Created by jaket on 18/01/2026.
//

#include <cassert>

#include "runtime/Type.h"

#include "error_handling/error_messages.h"
#include "runtime/utils/monomorphize.h"
#include "utils/string_utils.h"
#include "runtime/interface.h"
#include "error_handling/errors/CompileError.h"

namespace mxslc::runtime
{
    using container_utils::lock;

    TypePtr Type::Bool = resolve("boolean");
    TypePtr Type::Int = resolve("integer");
    TypePtr Type::Float = resolve("float");
    TypePtr Type::String = resolve("string");
    TypePtr Type::Filename = resolve("filename");
    TypePtr Type::Vec2 = resolve("vector2");
    TypePtr Type::Vec3 = resolve("vector3");
    TypePtr Type::Vec4 = resolve("vector4");
    TypePtr Type::Color3 = resolve("color3");
    TypePtr Type::Color4 = resolve("color4");
    TypePtr Type::Mat3 = resolve("matrix33");
    TypePtr Type::Mat4 = resolve("matrix44");
    TypePtr Type::Void = resolve("void");
    TypePtr Type::Auto = resolve("auto");

    Type::Type(string name, DebugInfo debug_info) : name_{std::move(name)}, debug_info_{std::move(debug_info)} { }

    Type::Type(vector<Field> fields) : fields_{std::move(fields)}
    {
        validate();
    }

    Type::Type(const vector<TypePtr>& field_types)
    {
        fields_.reserve(field_types.size());
        for (const TypePtr& field_type : field_types)
            fields_.emplace_back(field_type);
    }

    Type::Type(string name, vector<Field> fields)
        : name_{std::move(name)}, fields_{std::move(fields)}
    {
        validate();
    }

    Type::Type(string name, vector<Field> fields, vector<weak_ptr<Function>> methods)
        : name_{std::move(name)}, fields_{std::move(fields)}, methods_{std::move(methods)}
    {
        validate();
    }

    Type::Type(string name, TypePtr template_type)
        : name_{std::move(name)}, template_type_{std::move(template_type)}
    {

    }

    Type::Type(string name, vector<Field> fields, TypePtr template_type)
        : name_{std::move(name)}, fields_{std::move(fields)}, template_type_{std::move(template_type)}
    {
        validate();
    }

    Type::Type(const TypePtr& field_type, const size_t field_count)
    {
        fields_.reserve(field_count);
        for (size_t i = 0; i < field_count; ++i)
            fields_.emplace_back(field_type);
    }

    TypePtr Type::monomorphize(const TypePtr& template_type) const
    {
        auto&& [name, fields, template_type2] = runtime_utils::monomorphize_all(template_type, name_, fields_, template_type_);
        return create_type(std::move(name), std::move(fields), std::move(template_type2));
    }

    void Type::add_field(Field field)
    {
        fields_.push_back(std::move(field));
        validate();
    }

    bool Type::has_field(const string& name) const
    {
        for (const Field& field : fields_)
        {
            if (field.has_name() and field.name() == name)
                return true;
        }

        return false;
    }

    const Field& Type::field(const size_t index) const
    {
        if (index < fields_.size())
            return fields_.at(index);

        throw out_of_range_error(index, fields_.size());
    }

    const Field& Type::field(const string& name) const
    {
        for (const Field& field : fields_)
        {
            if (field.has_name() and field.name() == name)
                return field;
        }

        throw type_error("Expression of type " + to_string() + " does not have a field with the name " + name + ".");
    }

    size_t Type::field_index(const string& name) const
    {
        size_t i = 0;
        for (const Field& field : fields_)
        {
            if (field.has_name() and field.name() == name)
                return i;
            ++i;
        }

        throw type_error("Expression of type " + to_string() + " does not have a field with the name " + name + ".");
    }

    void Type::add_method(weak_ptr<Function> method)
    {
        methods_.push_back(std::move(method));
    }

    vector<FuncPtr> Type::methods() const
    {
        return lock(methods_);
    }

    size_t Type::component_count() const
    {
        if (is<mx::Vector2>()) return 2;
        if (is<mx::Vector3>()) return 3;
        if (is<mx::Vector4>()) return 4;
        if (is<mx::Color3>()) return 3;
        if (is<mx::Color4>()) return 4;
        if (is<mx::Matrix33>()) return 9;
        if (is<mx::Matrix44>()) return 16;
        return 1;
    }

    namespace
    {
        bool is_vector_compatible(const Type& vec_type, const Type& type)
        {
            assert(vec_type.is_vector());

            if (type.is_tuple())
                return type.template_type()->is<float>();

            if (type.has_name())
                return false;

            if (not type.has_fields())
                return false;

            for (size_t i = 0; i < type.field_count(); i++)
            {
                if (not type.field_type(i)->is<float>())
                    return false;
            }

            return vec_type.component_count() == type.field_count();
        }

        bool is_tuple_compatible(const Type& tuple_type, const Type& type)
        {
            if (type.is_vector())
                return tuple_type.template_type()->is<float>();

            if (not type.has_fields())
                return false;

            for (const Field& field : type.fields())
            {
                if (not field.type()->is_compatible_with(tuple_type.template_type()))
                    return false;
            }

            return true;
        }
    }

    bool Type::is_compatible_with(const TypePtr& other) const
    {
        if (other == nullptr)
            return false;

        assert(is_resolved_);
        assert(other->is_resolved_);

        if (is_auto() or other->is_auto())
            return true;

        if (is<string>() and other->is<fs::path>())
            return true;

        if (is_vector() and is_vector_compatible(*this, *other))
            return true;

        if (other->is_vector() and is_vector_compatible(*other, *this))
            return true;

        //if (is_tuple() and is_tuple_compatible(*this, *other))
        //    return true;

        if (other->is_tuple() and is_tuple_compatible(*other, *this))
            return true;

        if (has_name() and other->has_name())
            return name_ == other->name_;

        if (field_count() != other->field_count())
            return false;

        for (size_t i = 0; i < field_count(); i++)
        {
            if (not field_type(i)->is_compatible_with(other->field_type(i)))
                return false;
        }

        return true;
    }

    bool Type::is_compatible_with(const vector<TypePtr>& types) const
    {
        for (const TypePtr& type : types)
        {
            if (is_compatible_with(type))
                return true;
        }

        return false;
    }

    bool Type::equals(const ConstTypePtr& other, const bool field_names) const
    {
        if (other == nullptr)
            return false;

        assert(is_resolved_);
        assert(other->is_resolved_);

        //if (is_tuple() and not other->has_name() and type_utils::has_monotyped_fields(other, template_type()))
        //    return true;
        //
        //if (other->is_tuple() and not has_name() and type_utils::has_monotyped_fields(shared_from_this(), other->template_type()))
        //    return true;

        if (name_ != other->name_)
            return false;

        if (field_count() != other->field_count())
            return false;

        for (size_t i = 0; i < field_count(); i++)
        {
            if (not field_type(i)->equals(other->field_type(i), field_names))
                return false;
            if (field_names and field_name(i) != other->field_name(i))
                return false;
        }

        return true;
    }

    bool Type::is_in(const vector<TypePtr>& types) const
    {
        for (const TypePtr& type : types)
        {
            if (equals(type))
                return true;
        }

        return false;
    }

    TypePtr Type::of(const mx::NodeGraphPtr& node_graph)
    {
        if (node_graph->getOutputCount() == 1)
            return Type::of(node_graph->getOutputs()[0]);

        vector<TypePtr> types;
        for (const mx::OutputPtr& output : node_graph->getOutputs())
            types.push_back(Type::of(output));
        TypePtr result = create_type(types);
        result->set_resolved();
        return result;
    }

    TypePtr Type::of(const mx::TypedElementPtr& value)
    {
        return resolve(value->getType());
    }

    TypePtr Type::tuple_of(TypePtr template_type)
    {
        TypePtr type = create_type(TypeName::Tuple, template_type);
        if (template_type->is_resolved())
            type->set_resolved();
        return type;
    }

    vector<TypePtr> Type::tuples_of(const vector<TypePtr>& template_types)
    {
        vector<TypePtr> result;
        result.reserve(template_types.size());
        for (const TypePtr& type : template_types)
            result.push_back(Type::tuple_of(type));
        return result;
    }

    TypePtr Type::unnamed_struct(TypePtr field_type, const size_t field_count)
    {
        assert(field_type->is_resolved());
        assert(field_count > 0);

        vector<Field> fields;
        fields.reserve(field_count);
        for (size_t i = 0; i < field_count; ++i)
            fields.emplace_back(field_type);
        TypePtr type = create_type(std::move(fields));
        type->set_resolved();
        return type;
    }

    TypePtr Type::unnamed_struct(const vector<TypePtr>& field_types)
    {
        for (const TypePtr& field_type : field_types)
            assert(field_type->is_resolved());

        TypePtr type = create_type(field_types);
        type->set_resolved();
        return type;
    }

    TypePtr Type::resolve(const string& name)
    {
        TypePtr type = create_type(name);
        type->set_resolved();
        return type;
    }

    void Type::validate() const
    {
        if (not has_fields())
            return;

        const bool has_names = fields_[0].has_name();
        for (const Field& field : fields_)
        {
            if (field.has_name() != has_names)
                throw type_error("Either all type fields must be named or none of them.\nType: " + full_str());
        }
    }

    string Type::to_string() const
    {
        if (has_name())
        {
            if (is_tuple())
                return template_type_->to_string() + "[]";

            string result = name_;
            if (has_template_type())
                result += "<" + template_type_->to_string() + ">";
            return result;
        }

        if (not has_fields())
            return "{}";

        if (type_utils::has_monotyped_fields(shared_from_this()) and not field(0).has_name())
            return field_type(0)->to_string() + "[" + std::to_string(field_count()) + "]";
        else
            return "{" + join(fields_, ", ") + "}";
    }

    string Type::full_str() const
    {
        string result;
        if (has_name())
            result += name_;
        if (has_fields())
            result += "{" + join(fields_, ", ") + "}";
        return result;
    }
}
