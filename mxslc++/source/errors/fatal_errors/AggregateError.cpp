//
// Created by jaket on 17/12/2026.
//

#include "errors/fatal_errors/AggregateError.h"

namespace mxslc
{
    string AggregateError::to_string(const vector<ShadingLanguageXError>& errors)
    {
        string message = "The ShadingLanguageX compiler encountered " + std::to_string(errors.size()) + " error(s)\n";

        for (const ShadingLanguageXError& error : errors)
            message += error.what() + "\n"s;

        return message;
    }
}
