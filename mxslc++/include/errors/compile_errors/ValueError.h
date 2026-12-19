//
// Created by jaket on 15/12/2026.
//

#ifndef MXSLC_VALUEERROR_H
#define MXSLC_VALUEERROR_H

#include "errors/compile_errors/CompileError.h"

namespace mxslc
{
    class ValueError final : public CompileError
    {
    public:
        explicit ValueError(string message) : CompileError{CATEGORY, std::move(message)} { }
        ValueError(DebugInfo debug_info, string message) : CompileError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Value error";
    };
}

#endif //MXSLC_VALUEERROR_H
