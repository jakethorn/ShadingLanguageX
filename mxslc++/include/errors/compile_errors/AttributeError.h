//
// Created by jaket on 18/12/2026.
//

#ifndef MXSLC_ATTRIBUTEERROR_H
#define MXSLC_ATTRIBUTEERROR_H

#include "errors/compile_errors/CompileError.h"

namespace mxslc
{
    class AttributeError final : public CompileError
    {
    public:
        explicit AttributeError(string message) : CompileError{CATEGORY, std::move(message)} { }
        AttributeError(DebugInfo debug_info, string message) : CompileError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Attribute error";
    };
}

#endif //MXSLC_ATTRIBUTEERROR_H
