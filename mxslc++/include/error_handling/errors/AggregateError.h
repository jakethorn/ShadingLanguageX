//
// Created by jaket on 17/12/2026.
//

#ifndef MXSLC_AGGREGATEERROR_H
#define MXSLC_AGGREGATEERROR_H

#include "error_handling/errors/ShadingLanguageXError.h"

namespace mxslc
{
    class AggregateError final : public ShadingLanguageXError
    {
    public:
        explicit AggregateError(vector<ShadingLanguageXError> errors) : ShadingLanguageXError{to_string(errors)}, errors_{std::move(errors)} { }

        const vector<ShadingLanguageXError>& errors() const { return errors_; }

    private:
        static string to_string(const vector<ShadingLanguageXError>& errors);

        vector<ShadingLanguageXError> errors_;
    };
}

#endif //MXSLC_AGGREGATEERROR_H
