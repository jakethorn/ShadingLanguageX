//
// Created by jaket on 01/12/2026.
//

#include "errors/error_messages.h"
#include "runtime/Function.h"
#include "runtime/Type.h"
#include "runtime/variables/Variable.h"

namespace mxslc
{
    RuntimeError variable_undefined_error(const string& name)
    {
        return RuntimeError{"Variable not defined: " + name + "."};
    }

    RuntimeError variable_undefined_error(const VarPtr& var)
    {
        return variable_undefined_error(var->name());
    }

    RuntimeError variable_redefined_error(const VarPtr& var)
    {
        const string& var_name = var->name();

        if (var->debug_info().empty())
            return RuntimeError{"Variable with the name '" + var_name + "' already defined."};
        else
            return RuntimeError{"Variable with the name '" + var_name + "' already defined in " + var->debug_info().to_string() + "."};
    }

    RuntimeError function_redefined_error(const FuncPtr& func)
    {
        const string func_sig = func->signature();

        if (func->debug_info().empty())
            return RuntimeError{"Function already defined: " + func_sig + "."};
        else
            return RuntimeError{"Function already defined in " + func->debug_info().to_string() + ": " + func_sig + "."};
    }

    RuntimeError type_undefined_error(const string& name)
    {
        return RuntimeError{"Type not defined: " + name + "."};
    }

    RuntimeError type_redefined_error(const TypePtr& type)
    {
        const string& type_name = type->name();

        if (type->debug_info().empty())
            return RuntimeError{"Type with the name '" + type_name + "' already defined."};
        else
            return RuntimeError{"Type with the name '" + type_name + "' already defined in " + type->debug_info().to_string() + "."};
    }

    RuntimeError type_redefined_error(const string& name)
    {
        return RuntimeError{"Type already defined: " + name + "."};
    }

    TypeError binary_op_error(const string& op, const string& lhs_type, const string& rhs_type)
    {
        return TypeError{"Operator '" + op + "' not supported for values of type '" + lhs_type + "' and '" + rhs_type + "'."};
    }

    TypeError unary_op_error(const string& op, const string& rhs_type)
    {
        return TypeError{"Prefix operator '" + op + "' not supported for a value of type '" + rhs_type + "'."};
    }

    InternalError end_of_file_error(DebugInfo debug_info)
    {
        string filename = debug_info.path() ? debug_info.path()->filename().string() : "the file";
        string message = "The compiler encountered the end of " + std::move(filename) + " before it expected to, you likely have a syntax error in the code.";
        return InternalError{std::move(debug_info), std::move(message)};
    }
}
