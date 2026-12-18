//
// Created by jaket on 08/09/2026.
//

#ifndef MXSLC_MATERIALXVALIDATEERROR_H
#define MXSLC_MATERIALXVALIDATEERROR_H

#include "errors/ShadingLanguageXError.h"

namespace mxslc
{
    class MaterialXValidateError : public ShadingLanguageXError
    {
    public:
        explicit MaterialXValidateError(const string& message) : ShadingLanguageXError{format_message(message)} { }

    private:
        static string format_message(const string& message)
        {
            return message +
                "\nAttention! The ShadingLanguageX compiler produced an invalid MaterialX document."
                "\nPlease copy the above output along with your code and open a new issue here: github.com/jakethorn/ShadingLanguageX/issues";
        }
    };
}

#endif //MXSLC_MATERIALXVALIDATEERROR_H
