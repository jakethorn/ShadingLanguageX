//
// Created by jaket on 01/12/2026.
//

#include "errors/error_messages.h"
#include "runtime/Function.h"
#include "runtime/Type.h"
#include "runtime/variables/Variable.h"
#include "utils/string_utils.h"

namespace mxslc
{
    namespace
    {
        string insert_info(const DebugInfo& debug_info, string message)
        {
            if (debug_info.path())
                string_utils::replace_all(message, "$path", debug_info.path()->string());
            string_utils::replace_all(message, "$filename", debug_info.filename());
            string_utils::replace_all(message, "$line", std::to_string(debug_info.line()));
            return message;
        }

        string debug_info_switch(const DebugInfo& debug_info, const string& path_and_line, const string& just_path, const string& just_line, const string& nothing)
        {
            string message;
            if (not debug_info.filename().empty() and debug_info.line() > 0)
                message = path_and_line;
            else if (not debug_info.filename().empty())
                message = just_path;
            else if (debug_info.line() > 0)
                message = just_line;
            else
                message = nothing;
            message = insert_info(debug_info, message);
            return message;
        }
    }

    CompileError variable_undefined_error(const string& name)
    {
        return CompileError{"Variable not defined: " + name};
    }

    CompileError variable_undefined_error(const VarPtr& var)
    {
        return variable_undefined_error(var->name());
    }

    CompileError variable_redefined_error(const VarPtr& var)
    {
        const string& var_name = var->name();

        string message = debug_info_switch(
            var->debug_info(),
            "Variable already defined in $filename, line $line: " + var_name,
            "Variable already defined in $filename: " + var_name,
            "Variable already defined on line $line: " + var_name,
            "Variable already defined: " + var_name
        );

        return CompileError{std::move(message)};
    }

    CompileError function_redefined_error(const FuncPtr& func)
    {
        const string func_sig = func->signature();

        string message = debug_info_switch(
            func->debug_info(),
            "Function already defined in $filename, line $line: " + func_sig,
            "Function already defined in $filename: " + func_sig,
            "Function already defined on line $line: " + func_sig,
            "Function already defined: " + func_sig
        );

        return CompileError{std::move(message)};
    }

    CompileError type_undefined_error(const string& name)
    {
        return CompileError{"Type not defined: " + name};
    }

    CompileError type_redefined_error(const TypePtr& type)
    {
        const string& type_name = type->name();

        string message = debug_info_switch(
            type->debug_info(),
            "Type already defined in $filename, line $line: " + type_name,
            "Type already defined in $filename: " + type_name,
            "Type already defined on line $line: " + type_name,
            "Type already defined: " + type_name
        );

        return CompileError{std::move(message)};
    }
}
