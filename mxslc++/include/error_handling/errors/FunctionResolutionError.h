//
// Created by jaket on 27/06/2026.
//

#ifndef MXSLC_FUNCTIONRESOLUTIONERROR_H
#define MXSLC_FUNCTIONRESOLUTIONERROR_H

#include "common.h"
#include "error_handling/errors/CompileError.h"

namespace mxslc::runtime
{
    class FunctionQuery;
}

namespace mxslc
{
    class FunctionResolutionError final : public CompileError
    {
    public:
        explicit FunctionResolutionError(const string& message);
        FunctionResolutionError(const FunctionQuery& query, const vector<FuncPtr>& funcs);

    private:
        static string format_message(const FunctionQuery& query, const vector<FuncPtr>& funcs);

        inline static const string CATEGORY = "Function resolution error";
    };
}

#endif //MXSLC_FUNCTIONRESOLUTIONERROR_H
