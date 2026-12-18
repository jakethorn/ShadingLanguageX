//
// Created by jaket on 14/12/2026.
//

#ifndef MXSLC_INTERNALERROR_H
#define MXSLC_INTERNALERROR_H

#include "common.h"
#include "errors/ShadingLanguageXError.h"

namespace mxslc
{
    class InternalError final : public ShadingLanguageXError
    {
    public:
        explicit InternalError(string message) : ShadingLanguageXError{CATEGORY, std::move(message)} { }
        InternalError(DebugInfo debug_info, string message) : ShadingLanguageXError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Internal error";
    };
}

#endif //MXSLC_INTERNALERROR_H
