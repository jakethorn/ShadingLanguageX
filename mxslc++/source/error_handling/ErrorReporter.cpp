//
// Created by jaket on 04/12/2026.
//

#include "error_handling/ErrorReporter.h"

#include <utility>

#include "error_handling/errors/ShadingLanguageXError.h"
#include "error_handling/DebugInfo.h"
#include "error_handling/ErrorContext.h"
#include "error_handling/errors/AggregateError.h"

namespace mxslc
{
    vector<ShadingLanguageXError> ErrorReporter::errors_;
    unordered_map<fs::path, string> ErrorReporter::files_;

    void ErrorReporter::report(const ShadingLanguageXError& error)
    {
        errors_.push_back(error);
    }

    void ErrorReporter::report(DebugInfo debug_info, const ShadingLanguageXError& error)
    {
        ShadingLanguageXError err_copy = error;
        err_copy.set_debug_info(std::move(debug_info));
        report(err_copy);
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
        {
            ShadingLanguageXError error = errors_.front();
            errors_.clear();
            throw error;
        }
        else
        {
            AggregateError error{errors_};
            errors_.clear();
            throw error;
        }
    }

    void ErrorReporter::clear()
    {
        errors_.clear();
        files_.clear();
    }

    void ErrorReporter::add_file(fs::path file, string contents)
    {
        files_.emplace(std::move(file), std::move(contents));
    }

    ErrorContext ErrorReporter::get_error_context(const DebugInfo& debug_info, const size_t context_size)
    {
        const SharedPathPtr& file = debug_info.path();
        if (not file)
            return {};

        const auto it = files_.find(*file);
        if (it == files_.end())
            return {};

        return ErrorContext{it->second, debug_info.line(), context_size};
    }
}
