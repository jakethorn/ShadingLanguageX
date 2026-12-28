//
// Created by jaket on 01/12/2026.
//

#ifndef MXSLC_ERROR_MESSAGES_H
#define MXSLC_ERROR_MESSAGES_H

#include "common.h"
#include "error_handling/errors/InternalError.h"
#include "error_handling/errors/CompileError.h"

namespace mxslc
{
    CompileError variable_undefined_error(const string& name);
    CompileError variable_undefined_error(const VarPtr& var);
    CompileError variable_redefined_error(const VarPtr& var);
    CompileError function_redefined_error(const FuncPtr& func);
    CompileError type_undefined_error(const string& name);
    CompileError type_redefined_error(const TypePtr& type);
    CompileError type_redefined_error(const string& name);

    CompileError binary_op_error(const string& op, const string& lhs_type, const string& rhs_type);
    CompileError unary_op_error(const string& op, const string& rhs_type);

    InternalError end_of_file_error(DebugInfo debug_info);

    CompileError divide_by_zero_error();

    template<typename T, typename S>
    CompileError out_of_range_error(const T index, const S range)
    {
        return value_error("Index out of range (index: " + std::to_string(index) + ", range: " + std::to_string(range) + ").");
    }
}

#endif //MXSLC_ERROR_MESSAGES_H
