//
// Created by jaket on 01/12/2026.
//

#ifndef MXSLC_ERROR_MESSAGES_H
#define MXSLC_ERROR_MESSAGES_H

#include "common.h"
#include "errors/CompileError.h"

namespace mxslc
{
    CompileError variable_undefined_error(const string& name);
    CompileError variable_undefined_error(const VarPtr& var);
    CompileError variable_redefined_error(const VarPtr& var);
    CompileError function_redefined_error(const FuncPtr& func);
    CompileError type_undefined_error(const string& name);
    CompileError type_redefined_error(const TypePtr& type);
}

#endif //MXSLC_ERROR_MESSAGES_H
