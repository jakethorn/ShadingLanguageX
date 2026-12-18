//
// Created by jaket on 27/06/2026.
//

#ifndef MXSLC_AMBIGUOUSFUNCTIONERROR_H
#define MXSLC_AMBIGUOUSFUNCTIONERROR_H

#include "common.h"
#include "CompileError.h"

namespace mxslc::runtime
{
    class FunctionQuery;
}

namespace mxslc
{
    class AmbiguousFunctionError final : public CompileError
    {
    public:
        explicit AmbiguousFunctionError(const string& message);
        AmbiguousFunctionError(const FunctionQuery& query, const vector<FuncPtr>& funcs);

    private:
        static string format_message(const FunctionQuery& query, const vector<FuncPtr>& funcs);

        inline static const string CATEGORY = "Function resolution error";
    };
}

#endif //MXSLC_AMBIGUOUSFUNCTIONERROR_H
