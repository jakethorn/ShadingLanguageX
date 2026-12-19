//
// Created by jaket on 16/12/2026.
//

#ifndef MXSLC_MATERIALXERROR_H
#define MXSLC_MATERIALXERROR_H

#include "errors/compile_errors/CompileError.h"

namespace mxslc
{
    class MaterialXError final : public CompileError
    {
    public:
        explicit MaterialXError(string message) : CompileError{CATEGORY, std::move(message)} { }
        MaterialXError(DebugInfo debug_info, string message) : CompileError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "MaterialX error";
    };
}

#endif //MXSLC_MATERIALXERROR_H
