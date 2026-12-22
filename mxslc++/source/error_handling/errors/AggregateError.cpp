//
// Created by jaket on 17/12/2026.
//

#include "error_handling/errors/AggregateError.h"

namespace mxslc
{
    string AggregateError::to_string(const vector<ShadingLanguageXError>& errors)
    {
        if (errors.size() == 1)
            return errors.front().what();

        string message = "The ShadingLanguageX compiler encountered " + std::to_string(errors.size()) + " errors:\n";

        int i{1};
        for (const ShadingLanguageXError& error : errors)
            message += std::to_string(i++) + ") " + error.what();

        return message;
    }
}
