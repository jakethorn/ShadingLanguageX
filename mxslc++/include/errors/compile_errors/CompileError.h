//
// Created by jaket on 02/11/2025.
//

#ifndef FENNEC_COMPILEERROR_H
#define FENNEC_COMPILEERROR_H

#include "errors/ShadingLanguageXError.h"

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
}

#endif //FENNEC_COMPILEERROR_H
