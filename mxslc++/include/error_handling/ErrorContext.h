//
// Created by jaket on 17/12/2026.
//

#ifndef MXSLC_ERRORCONTEXT_H
#define MXSLC_ERRORCONTEXT_H

#include "common.h"
#include "utils/Stringable.h"

namespace mxslc
{
    class ErrorContext : public Stringable
    {
    public:
        ErrorContext() = default;
        ErrorContext(const string& file_contents, size_t error_line, size_t context_size);

        bool empty() const { return lines_.empty(); }

        string to_string() const override;

    private:
        size_t first_line_{0};
        size_t error_line_{0};
        vector<string> lines_;
    };
}

#endif //MXSLC_ERRORCONTEXT_H
