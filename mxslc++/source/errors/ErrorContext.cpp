//
// Created by jaket on 17/12/2026.
//

#include "errors/ErrorContext.h"

namespace mxslc
{
    ErrorContext::ErrorContext(const size_t first_line, const size_t error_line, vector<string> lines)
        : first_line_{first_line}, error_line_{error_line}, lines_{std::move(lines)} { }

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
