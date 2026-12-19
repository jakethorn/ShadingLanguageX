//
// Created by jaket on 01/12/2026.
//

#ifndef MXSLC_ERROR_MESSAGES_H
#define MXSLC_ERROR_MESSAGES_H

#include "common.h"
#include "fatal_errors/InternalError.h"
#include "compile_errors/TypeError.h"
#include "compile_errors/CompileError.h"
#include "compile_errors/RuntimeError.h"
#include "compile_errors/ValueError.h"

namespace mxslc
{
    RuntimeError variable_undefined_error(const string& name);
    RuntimeError variable_undefined_error(const VarPtr& var);
    RuntimeError variable_redefined_error(const VarPtr& var);
    RuntimeError function_redefined_error(const FuncPtr& func);
    RuntimeError type_undefined_error(const string& name);
    RuntimeError type_redefined_error(const TypePtr& type);
    RuntimeError type_redefined_error(const string& name);

    TypeError binary_op_error(const string& op, const string& lhs_type, const string& rhs_type);
    TypeError unary_op_error(const string& op, const string& rhs_type);

    InternalError end_of_file_error(DebugInfo debug_info);

    template<typename T, typename S>
    ValueError out_of_range_error(const T index, const S range)
    {
        return ValueError{"Index out of range (index: " + std::to_string(index) + ", range: " + std::to_string(range) + ")."};
    }
}

#endif //MXSLC_ERROR_MESSAGES_H
