//
// Created by jaket on 14/12/2026.
//

#include "errors/ShadingLanguageXError.h"
#include "Token.h"
#include "errors/ErrorReporter.h"

namespace mxslc
{
    namespace
    {
        // 80 - len("[ERROR]")
        constexpr size_t HEADER_WIDTH = 72;

        string format_location(const DebugInfo& debug_info)
        {
            const string filename = debug_info.filename();
            const string line = debug_info.line() > 0 ? std::to_string(debug_info.line()) : "";

            if (filename.empty())
                return line.empty() ? "" : "line " + line;
            return line.empty() ? filename : filename + ":" + line;
        }

        string format_header(const string& category, const string& location)
        {
            const string title = "-- " + (category.empty() ? "ERROR" : category) + " ";
            const string suffix = location.empty() ? "" : " " + location;
            const size_t length = title.size() + suffix.size();
            const size_t n_dashes = length < HEADER_WIDTH ? HEADER_WIDTH - length : 3;
            return title + string(n_dashes, '-') + suffix;
        }
    }

    ShadingLanguageXError::ShadingLanguageXError(string message) : message_{std::move(message)}
    {
        update_what();
    }

    ShadingLanguageXError::ShadingLanguageXError(string category, string message) : category_{std::move(category)}, message_{std::move(message)}
    {
        update_what();
    }

    ShadingLanguageXError::ShadingLanguageXError(DebugInfo debug_info, string message) : debug_info_{std::move(debug_info)}, message_{std::move(message)}
    {
        update_what();
    }

    ShadingLanguageXError::ShadingLanguageXError(string category, DebugInfo debug_info, string message) : category_{std::move(category)}, debug_info_{std::move(debug_info)}, message_{std::move(message)}
    {
        update_what();
    }

    const char* ShadingLanguageXError::what() const noexcept
    {
        return what_.c_str();
    }

    void ShadingLanguageXError::set_category(string category)
    {
        category_ = std::move(category);
        update_what();
    }

    const string& ShadingLanguageXError::category() const
    {
        return category_;
    }

    void ShadingLanguageXError::set_debug_info(DebugInfo debug_info)
    {
        if (has_debug_info())
            return;
        debug_info_ = std::move(debug_info);
        update_what();
    }

    bool ShadingLanguageXError::has_debug_info() const
    {
        return debug_info_.has_value() and (debug_info_->path() != nullptr or debug_info_->line() > 0);
    }

    const DebugInfo& ShadingLanguageXError::debug_info() const
    {
        return *debug_info_;
    }

    void ShadingLanguageXError::set_message(string message)
    {
        message_ = std::move(message);
        update_what();
    }

    const string& ShadingLanguageXError::message() const
    {
        return message_;
    }

    void ShadingLanguageXError::update_what()
    {
        const string location = has_debug_info() ? format_location(*debug_info_) : "";
        if (category_.empty() and location.empty())
        {
            what_ = message_;
            return;
        }

        // header
        what_ = format_header(category_, location) + "\n\n";

        // message block
        what_ += message_ + "\n";

        // only add newline is necessary
        if (message_.empty() or message_.back() != '\n')
            what_ += '\n';

        // context block
        if (has_debug_info())
        {
            const ErrorContext context = ErrorReporter::get_error_context(*debug_info_);
            if (not context.empty())
                what_ += context.to_string() + "\n\n";
        }
    }
}
