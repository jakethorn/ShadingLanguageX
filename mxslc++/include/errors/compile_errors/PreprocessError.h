//
// Created by jaket on 18/12/2026.
//

#ifndef MXSLC_PREPROCESSERROR_H
#define MXSLC_PREPROCESSERROR_H

#include "errors/compile_errors/CompileError.h"

namespace mxslc
{
    class PreprocessError final : public CompileError
    {
    public:
        explicit PreprocessError(string message) : CompileError{CATEGORY, std::move(message)} { }
        PreprocessError(DebugInfo debug_info, string message) : CompileError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Preprocess error";
    };
}

#endif //MXSLC_PREPROCESSERROR_H
