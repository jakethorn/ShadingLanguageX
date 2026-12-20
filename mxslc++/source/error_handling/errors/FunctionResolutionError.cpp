//
// Created by jaket on 27/06/2026.
//

#include "error_handling/errors/FunctionResolutionError.h"
#include "runtime/Function.h"
#include "runtime/FunctionQuery.h"
#include "runtime/Type.h"

namespace mxslc
{
    FunctionResolutionError::FunctionResolutionError(const string& message) : CompileError{CATEGORY, message}
    {

    }

    FunctionResolutionError::FunctionResolutionError(const FunctionQuery& query, const vector<FuncPtr>& funcs)
        : FunctionResolutionError{format_message(query, funcs)}
    {

    }

    string FunctionResolutionError::format_message(const FunctionQuery& query, const vector<FuncPtr>& funcs)
    {
        const string func_type = query.has_class_type() ? "method" : "function";
        const string func_name = query.has_class_type() ? (*query.class_type)->to_string() + "." + *query.name : *query.name;

        string message;
        if (funcs.empty())
        {
            message = "No " + func_type + " could be found with the name: " + func_name + ".";
        }
        else if (funcs.size() == 1)
        {
            message = "No " + func_type + " could be found with the signature:";
            message += "\n    " + query.to_string();
            message += "\nPossible match:";
            for (const FuncPtr& func : funcs)
                message += "\n    " + func->header();
        }
        else
        {
            message = "The " + func_type + " signature is ambiguous:";
            message += "\n    " + query.to_string();
            message += "\nPossible matches:";
            for (const FuncPtr& func : funcs)
                message += "\n    " + func->header();
        }

        return message;
    }
}
