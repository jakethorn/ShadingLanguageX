//
// Created by jaket on 01/12/2026.
//

#include "errors/DebugInfo.h"
#include "Token.h"

namespace mxslc
{
    DebugInfo::DebugInfo(const Token& token) : path_{token.debug_info().path_}, line_{token.debug_info().line_}
    {

    }
}
