//
// Created by jaket on 18/12/2026.
//

#ifndef MXSLC_SERIALIZEERROR_H
#define MXSLC_SERIALIZEERROR_H

#include "errors/compile_errors/CompileError.h"

namespace mxslc
{
    class SerializeError final : public CompileError
    {
    public:
        explicit SerializeError(string message) : CompileError{CATEGORY, std::move(message)} { }
        SerializeError(DebugInfo debug_info, string message) : CompileError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Serialize error";
    };
}

#endif //MXSLC_SERIALIZEERROR_H
