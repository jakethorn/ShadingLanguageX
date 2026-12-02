//
// Created by jaket on 14/11/2025.
//

#include "errors/CompileError.h"
#include "Token.h"

namespace mxslc
{
    CompileError::CompileError(const char* message) : message_{message} { }
    CompileError::CompileError(string message) : message_{std::move(message)} { }
    CompileError::CompileError(const DebugInfo& debug_info, const char* message) : debug_info_{to_string(debug_info)}, message_{message} { }
    CompileError::CompileError(const DebugInfo& debug_info, string message) : debug_info_{to_string(debug_info)}, message_{std::move(message)} { }
    CompileError::CompileError(const Token& token, const char* message) : debug_info_{to_string(token.debug_info())}, message_{message} { }
    CompileError::CompileError(const Token& token, string message) : debug_info_{to_string(token.debug_info())}, message_{std::move(message)} { }

    const char* CompileError::what() const noexcept
    {
        full_message_ = debug_info_ + message_;
        return full_message_.c_str();
    }

    void CompileError::set_debug_info(const DebugInfo& debug_info)
    {
        if (debug_info_.empty())
            debug_info_ = to_string(debug_info);
    }

    void CompileError::set_debug_info(const Token& token)
    {
        if (debug_info_.empty())
            debug_info_ = to_string(token.debug_info());
    }

    void CompileError::set_message(string message)
    {
        message_ = std::move(message);
    }

    string CompileError::message() const
    {
        return message_;
    }

    string CompileError::to_string(const DebugInfo& debug_info)
    {
        if (debug_info.line() == 0)
            return "";
        if (debug_info.filename().empty())
            return "line " + std::to_string(debug_info.line()) + ": ";
        return debug_info.filename() + ", line " + std::to_string(debug_info.line()) + ": ";
    }
}
