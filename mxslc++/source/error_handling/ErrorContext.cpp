//
// Created by jaket on 17/12/2026.
//

#include "error_handling/ErrorContext.h"

#include <sstream>

namespace mxslc
{
    ErrorContext::ErrorContext(const string& file_contents, const size_t error_line, const size_t context_size)
        : first_line_{error_line > context_size ? error_line - context_size : 1}, error_line_{error_line}
    {
        if (error_line == 0)
            return;

        const size_t last_line = error_line + context_size;

        std::istringstream stream{file_contents};
        string text;
        for (size_t i = 1; i <= last_line and std::getline(stream, text); ++i)
        {
            if (i < first_line_)
                continue;
            if (not text.empty() and text.back() == '\r')
                text.pop_back();
            lines_.push_back(std::move(text));
        }
    }

    string ErrorContext::to_string() const
    {
        if (empty())
            return "";

        const size_t last_line = first_line_ + lines_.size() - 1;
        const size_t width = std::to_string(last_line).size();

        string result;
        for (size_t i = 0; i < lines_.size(); ++i)
        {
            const size_t line = first_line_ + i;
            const string number = std::to_string(line);
            result += line == error_line_ ? "-> " : "   ";
            result += string(width - number.size(), ' ') + number;
            result += " | " + lines_[i] + '\n';
        }

        return result;
    }
}
