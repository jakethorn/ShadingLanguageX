//
// Created by jaket on 18/12/2026.
//

#ifndef MXSLC_DECOMPILEERROR_H
#define MXSLC_DECOMPILEERROR_H

#include "common.h"
#include "errors/ShadingLanguageXError.h"

namespace mxslc
{
    class DecompileError final : public ShadingLanguageXError
    {
    public:
        explicit DecompileError(string message) : ShadingLanguageXError{CATEGORY, std::move(message)} { }
        DecompileError(DebugInfo debug_info, string message) : ShadingLanguageXError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Decompile error";
    };
}

#endif //MXSLC_DECOMPILEERROR_H
