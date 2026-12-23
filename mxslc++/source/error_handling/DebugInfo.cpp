//
// Created by jaket on 01/12/2026.
//

#include "error_handling/DebugInfo.h"
#include "Token.h"

namespace mxslc
{
    DebugInfo::DebugInfo(const Token& token) : path_{token.debug_info().path_}, line_{token.debug_info().line_}, is_stdlib_{token.debug_info().is_stdlib_}
    {

    }

    string DebugInfo::to_string() const
    {
        if (path_ and line_ > 0)
            return filename() + ':' + std::to_string(line_);
        if (path_)
            return filename();
        if (line_ > 0)
            return "line " + std::to_string(line_);
        return "";
    }
}
