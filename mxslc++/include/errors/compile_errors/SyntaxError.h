//
// Created by jaket on 13/12/2026.
//

#ifndef MXSLC_SYNTAXERROR_H
#define MXSLC_SYNTAXERROR_H

#include "errors/compile_errors/CompileError.h"

namespace mxslc
{
    class SyntaxError final : public CompileError
    {
    public:
        explicit SyntaxError(string message) : CompileError{CATEGORY, std::move(message)} { }
        SyntaxError(DebugInfo debug_info, string message) : CompileError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Syntax error";
    };
}

#endif //MXSLC_SYNTAXERROR_H
