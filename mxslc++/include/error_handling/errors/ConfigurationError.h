//
// Created by jaket on 14/12/2026.
//

#ifndef MXSLC_CONFIGURATIONERROR_H
#define MXSLC_CONFIGURATIONERROR_H

#include "error_handling/errors/ShadingLanguageXError.h"

namespace mxslc
{
    class ConfigurationError final : public ShadingLanguageXError
    {
    public:
        explicit ConfigurationError(string message) : ShadingLanguageXError{CATEGORY, std::move(message)} { }
        ConfigurationError(DebugInfo debug_info, string message) : ShadingLanguageXError{CATEGORY, std::move(debug_info), std::move(message)} { }

    private:
        inline static const string CATEGORY = "Configuration error";
    };
}

#endif //MXSLC_CONFIGURATIONERROR_H
