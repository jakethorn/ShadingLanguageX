//
// Created by jaket on 14/12/2026.
//

#ifndef MXSLC_TYPEERROR_H
#define MXSLC_TYPEERROR_H

#include "errors/compile_errors/CompileError.h"

namespace mxslc
{
    class TypeError final : public CompileError
    {
    public:
        explicit TypeError(string message) : CompileError{CATEGORY, std::move(message)} { }
        TypeError(DebugInfo debug_info, string message) : CompileError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Type error";
    };
}

#endif //MXSLC_TYPEERROR_H
