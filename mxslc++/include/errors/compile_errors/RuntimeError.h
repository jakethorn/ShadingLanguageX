//
// Created by jaket on 14/12/2026.
//

#ifndef MXSLC_RUNTIMEERROR_H
#define MXSLC_RUNTIMEERROR_H

#include "errors/compile_errors/CompileError.h"

namespace mxslc
{
    class RuntimeError final : public CompileError
    {
    public:
        explicit RuntimeError(string message) : CompileError{CATEGORY, std::move(message)} { }
        RuntimeError(DebugInfo debug_info, string message) : CompileError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Runtime error";
    };
}

#endif //MXSLC_RUNTIMEERROR_H
