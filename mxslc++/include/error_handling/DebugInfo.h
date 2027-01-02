//
// Created by jaket on 01/12/2026.
//

#ifndef MXSLC_DEBUGINFO_H
#define MXSLC_DEBUGINFO_H

#include "common.h"
#include "utils/Stringable.h"

namespace mxslc
{
    class Token;

    class DebugInfo : public Stringable
    {
    public:
        DebugInfo() = default;
        explicit DebugInfo(const fs::path& path) : path_{std::make_shared<fs::path>(path)} { }
        explicit DebugInfo(SharedPathPtr path) : path_{std::move(path)} { }
        explicit DebugInfo(const size_t line) : line_{line} { }
        DebugInfo(const fs::path& path, const size_t line) : path_{std::make_shared<fs::path>(path)}, line_{line} { }
        DebugInfo(SharedPathPtr path, const size_t line) : path_{std::move(path)}, line_{line} { }

        // Token copier
        DebugInfo(const Token& token);

        bool empty() const { return path_ == nullptr and line_ == 0; }

        const SharedPathPtr& path() const { return path_; }
        string filename() const { return path_ ? path_->filename().string() : ""; }
        size_t line() const { return line_; }

        void set_is_stdlib() { is_stdlib_ = true; }
        bool is_stdlib() const { return is_stdlib_; }

        string to_string() const override;

    private:
        SharedPathPtr path_;
        size_t line_{0};
        size_t column_{0};

        bool is_stdlib_{false};
    };
}

#endif //MXSLC_DEBUGINFO_H
