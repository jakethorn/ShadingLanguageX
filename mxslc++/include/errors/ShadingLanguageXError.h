//
// Created by jaket on 14/12/2026.
//

#ifndef MXSLC_SHADINGLANGUAGEXERROR_H
#define MXSLC_SHADINGLANGUAGEXERROR_H

#include <exception>

#include "common.h"
#include "errors/DebugInfo.h"

namespace mxslc
{
    class ShadingLanguageXError : public std::exception
    {
    public:
        explicit ShadingLanguageXError(string message);
        ShadingLanguageXError(string category, string message);
        ShadingLanguageXError(DebugInfo debug_info, string message);
        ShadingLanguageXError(string category, DebugInfo debug_info, string message);

        const char* what() const noexcept override;

        void set_category(string category);
        const string& category() const;

        void set_debug_info(DebugInfo debug_info);
        bool has_debug_info() const;
        const DebugInfo& debug_info() const;

        void set_message(string message);
        const string& message() const;

    private:
        void update_what();

        string category_;
        optional<DebugInfo> debug_info_;
        string message_;

        string what_;
    };
}

#endif //MXSLC_SHADINGLANGUAGEXERROR_H
