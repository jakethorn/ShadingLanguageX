//
// Created by jaket on 04/12/2026.
//

#include "errors/ErrorReporter.h"

#include <sstream>
#include <utility>

#include "errors/ShadingLanguageXError.h"
#include "errors/DebugInfo.h"
#include "errors/ErrorContext.h"
#include "errors/fatal_errors/AggregateError.h"
#include "utils/io_utils.h"
#include "utils/Logger.h"

namespace mxslc
{
    vector<ShadingLanguageXError> ErrorReporter::errors_;
    unordered_map<fs::path, string> ErrorReporter::files_;

    void ErrorReporter::report(string message)
    {
        report(ShadingLanguageXError{std::move(message)});
    }

    void ErrorReporter::report(const ShadingLanguageXError& error)
    {
        errors_.push_back(error);
    }

    void ErrorReporter::report(DebugInfo debug_info, string message)
    {
        report(ShadingLanguageXError{std::move(debug_info), std::move(message)});
    }

    void ErrorReporter::report(DebugInfo debug_info, const ShadingLanguageXError& error)
    {
        ShadingLanguageXError err_copy = error;
        err_copy.set_debug_info(std::move(debug_info));
        report(err_copy);
    }

    void ErrorReporter::report(string category, DebugInfo debug_info, string message)
    {
        report(ShadingLanguageXError{std::move(category), std::move(debug_info), std::move(message)});
    }

    size_t ErrorReporter::size()
    {
        return errors_.size();
    }

    bool ErrorReporter::empty()
    {
        return errors_.empty();
    }

    void ErrorReporter::throw_if_errors()
    {
        if (empty())
            return;

        if (size() == 1)
            throw errors_.front();
        else
            throw AggregateError{errors_};
    }

    void ErrorReporter::clear()
    {
        errors_.clear();
        files_.clear();
    }

    void ErrorReporter::add_file(fs::path file)
    {
        try
        {
            string contents = io_utils::read_file(file);
            add_file(std::move(file), std::move(contents));
        }
        catch (std::exception&)
        {
            Logger::warning("Error reporter was unable to read the file: " + file.string() + ". Error diagnostic information might be reduced.");
        }
    }

    void ErrorReporter::add_file(fs::path file, string contents)
    {
        files_.emplace(std::move(file), std::move(contents));
    }

    ErrorContext ErrorReporter::get_error_context(const DebugInfo& debug_info, const size_t context_size)
    {
        const SharedPathPtr& file = debug_info.path();
        const size_t line = debug_info.line();
        if (not file or line == 0)
            return {};

        const auto it = files_.find(*file);
        if (it == files_.end())
            return {};

        const size_t first_line = line > context_size ? line - context_size : 1;
        const size_t last_line = line + context_size;

        vector<string> lines;
        std::istringstream contents{it->second};
        string text;
        for (size_t i = 1; i <= last_line and std::getline(contents, text); ++i)
        {
            if (i < first_line)
                continue;
            if (not text.empty() and text.back() == '\r')
                text.pop_back();
            lines.push_back(std::move(text));
        }
        return ErrorContext{first_line, line, std::move(lines)};
    }
}
