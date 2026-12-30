//
// Created by jaket on 10/07/2026.
//

#include <cassert>

#include "runtime/utils/type_utils.h"

#include "runtime/interface.h"
#include "runtime/Runtime.h"
#include "runtime/Scope.h"
#include "runtime/Type.h"
#include "runtime/variables/Variable.h"

namespace mxslc::type_utils
{
    class TypeAPI
    {
    public:
        static void set_resolved(const TypePtr& type)
        {
            type->set_resolved();
        }
    };

    TypePtr resolve(const string& type_name)
    {
        return Runtime::get().scope().get_type(type_name);
    }

    TypePtr resolve(const TypePtr& type)
    {
        if (type == nullptr)
            return nullptr;
        return Runtime::get().scope().resolve_type(type);
    }

    TypePtr resolve(const vector<TypePtr>& fields)
    {
        return Type::unnamed_struct(fields);
    }

    bool contains_auto(const TypePtr& type)
    {
        if (type->is_auto())
            return true;
        if (type->has_fields())
        {
            for (const Field& field : type->fields())
            {
                if (contains_auto(field.type()))
                    return true;
            }
        }
        return false;
    }

    TypePtr replace_auto(const TypePtr& original_type, const TypePtr& replacement_type)
    {
        assert(original_type->is_resolved());
        assert(replacement_type->is_resolved());

        if (original_type->is_auto())
        {
            return replacement_type;
        }

        if (original_type->has_fields())
        {
            vector<Field> fields;
            fields.reserve(original_type->field_count());
            for (size_t i = 0; i < original_type->field_count(); ++i)
            {
                Field original_field = original_type->field(i);
                fields.emplace_back(
                    original_field.modifiers(),
                    replace_auto(original_field.type(), replacement_type->field_type(i)),
                    original_field.name()
                );
            }

            TypePtr replaced_type = create_type(original_type->name(), std::move(fields));
            TypeAPI::set_resolved(replaced_type);

            return replaced_type;
        }

        return original_type;
    }

    bool contains_tuple(const TypePtr& type)
    {
        if (type->is_tuple())
            return true;
        if (type->has_fields())
        {
            for (const Field& field : type->fields())
            {
                if (contains_tuple(field.type()))
                    return true;
            }
        }
        return false;
    }

    TypePtr replace_tuple(const TypePtr& original_type, const TypePtr& replacement_type)
    {
        assert(original_type->is_resolved());
        assert(replacement_type->is_resolved());

        if (original_type->is_tuple())
        {
            if (replacement_type->is_compatible_with(original_type))
                return replacement_type;
            else
                throw type_error("replacement type is not compatible with original type");
        }

        if (original_type->has_fields())
        {
            vector<Field> fields;
            fields.reserve(original_type->field_count());
            for (size_t i = 0; i < original_type->field_count(); ++i)
            {
                Field original_field = original_type->field(i);
                fields.emplace_back(
                    original_field.modifiers(),
                    replace_tuple(original_field.type(), replacement_type->field_type(i)),
                    original_field.name()
                );
            }

            TypePtr replaced_type = create_type(original_type->name(), std::move(fields));
            TypeAPI::set_resolved(replaced_type);

            return replaced_type;
        }

        return original_type;
    }

    bool has_monotyped_fields(const ConstTypePtr& type, const ConstTypePtr& field_type)
    {
        if (not type->has_fields())
            return false;

        const ConstTypePtr target_type = field_type ? field_type : type->field_type(0);
        for (const Field& field : type->fields())
        {
            if (not field.type()->equals(target_type))
                return false;
        }

        return true;
    }

    string to_string(const vector<TypePtr>& types)
    {
        if (types.empty())
            return "";

        if (types.size() == 1)
            return types[0]->to_string();

        string result = "(";
        for (size_t i = 0; i < types.size(); ++i)
        {
            result += types[i]->to_string();
            if (i < types.size() - 1)
                result += ", ";
        }
        result += ')';
        return result;
    }
}
