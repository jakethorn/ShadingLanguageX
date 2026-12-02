//
// Created by jaket on 02/11/2025.
//

#ifndef FENNEC_COMPILEERROR_H
#define FENNEC_COMPILEERROR_H

#include <exception>

#include "common.h"

namespace mxslc
{
    class DebugInfo;
    class Token;

    class CompileError : public std::exception
    {
    public:
        explicit CompileError(const char* message);
        explicit CompileError(string message);
        CompileError(const DebugInfo& debug_info, const char* message);
        CompileError(const DebugInfo& debug_info, string message);
        CompileError(const Token& token, const char* message);
        CompileError(const Token& token, string message);

        const char* what() const noexcept override;

        void set_debug_info(const DebugInfo& debug_info);
        void set_debug_info(const Token& token);
        void set_message(string message);
        string message() const;

    private:
        static string to_string(const DebugInfo& debug_info);

        string debug_info_;
        string message_;
        mutable string full_message_;
    };
}

#endif //FENNEC_COMPILEERROR_H
