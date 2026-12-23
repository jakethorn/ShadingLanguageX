//
// Created by jaket on 16/12/2026.
//

#ifndef MXSLC_IOERROR_H
#define MXSLC_IOERROR_H

#include "error_handling/errors/ShadingLanguageXError.h"

namespace mxslc
{
    class IOError final : public ShadingLanguageXError
    {
    public:
        explicit IOError(string message) : ShadingLanguageXError{CATEGORY, std::move(message)} { }
        IOError(DebugInfo debug_info, string message) : ShadingLanguageXError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "IO error";
    };
}

#endif //MXSLC_IOERROR_H
