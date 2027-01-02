//
// Created by jaket on 04/11/2026.
//

#include "reflection/Reflection.h"

#include <algorithm>

#include "TokenType.h"
#include "runtime/Scope.h"
#include "runtime/utils/TypeName.h"
#include "utils/container_utils.h"
#include "utils/string_utils.h"

namespace mxslc::reflection
{
    using container_utils::extend;
    using runtime_utils::TypeName;
    using string_utils::starts_with;

    namespace
    {
        template<typename T>
        void sort_and_remove_duplicates(vector<T>& items)
        {
            std::sort(items.begin(), items.end());
            items.erase(std::unique(items.begin(), items.end()), items.end());
        }

        bool is_callable_function_name(const string& name)
        {
            return not TokenType{name}.is_keyword() and not starts_with(name, "__");
        }
    }

    void Reflection::add_global(string name, TypePtr type, VarPtr value)
    {
        // globals in different scopes are the same global
        for (const GlobalInfo& global : globals_)
            if (global.name == name)
                return;
        globals_.push_back(GlobalInfo{std::move(name), std::move(type), std::move(value)});
    }

    void Reflection::collect_info()
    {
        collect_types();
        collect_functions();
    }

    void Reflection::collect_types()
    {
        types_ = scope().get_all_types();
        extend(types_, {
            TypeInfo{TypeName::Auto, "mxsl_stdlib"},
            TypeInfo{TypeName::Void, "mxsl_stdlib"},
            TypeInfo{TypeName::T, "mxsl_stdlib"},
        });
        sort_and_remove_duplicates(types_);
    }

    void Reflection::collect_functions()
    {
        functions_.clear();
        for (FunctionInfo& func : scope().get_all_functions())
        {
            if (is_callable_function_name(func.name))
                functions_.push_back(std::move(func));
        }

        sort_and_remove_duplicates(functions_);
    }
}
