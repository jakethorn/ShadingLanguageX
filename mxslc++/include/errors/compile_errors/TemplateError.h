//
// Created by jaket on 14/12/2026.
//

#ifndef MXSLC_TEMPLATEERROR_H
#define MXSLC_TEMPLATEERROR_H

#include "errors/compile_errors/CompileError.h"

namespace mxslc
{
    class TemplateError final : public CompileError
    {
    public:
        explicit TemplateError(string message) : CompileError{CATEGORY, std::move(message)} { }
        TemplateError(DebugInfo debug_info, string message) : CompileError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Template error";
    };
}

#endif //MXSLC_TEMPLATEERROR_H
