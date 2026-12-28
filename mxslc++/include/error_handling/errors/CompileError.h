//
// Created by jaket on 02/11/2025.
//

#ifndef FENNEC_COMPILEERROR_H
#define FENNEC_COMPILEERROR_H

#include "error_handling/errors/ShadingLanguageXError.h"

namespace mxslc
{
    class CompileError : public ShadingLanguageXError
    {
    public:
        explicit CompileError(string message) : ShadingLanguageXError{CATEGORY, std::move(message)} { }
        CompileError(string category, string message) : ShadingLanguageXError{std::move(category), std::move(message)} { }
        CompileError(DebugInfo debug_info, string message) : ShadingLanguageXError{CATEGORY, std::move(debug_info), std::move(message)} { }
        CompileError(string category, DebugInfo debug_info, string message) : ShadingLanguageXError{std::move(category), std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Compile error";
    };

    template<typename... Args>
    CompileError compile_error(Args&&... args)
    {
        return CompileError{std::forward<Args>(args)...};
    }

#define ERROR_DEF(func_name, cat) inline CompileError func_name(string message) { return compile_error(cat, std::move(message)); } \
    inline CompileError func_name(DebugInfo debug_info, string message) { return compile_error(cat, std::move(debug_info), std::move(message)); }

    ERROR_DEF(attribute_error, "Attribute error");
    ERROR_DEF(materialx_error, "MaterialX error");
    ERROR_DEF(preprocess_error, "Preprocess error");
    ERROR_DEF(runtime_error, "Runtime error");
    ERROR_DEF(scanning_error, "Scanning error");
    ERROR_DEF(serialize_error, "Serialize error");
    ERROR_DEF(syntax_error, "Syntax error");
    ERROR_DEF(template_error, "Template error");
    ERROR_DEF(type_error, "Type error");
    ERROR_DEF(value_error, "Value error");

#undef ERROR_DEF
}

#endif //FENNEC_COMPILEERROR_H
