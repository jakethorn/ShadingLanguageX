//
// Created by mxslc contributors
//

#ifndef MXSLC_FUNCTIONINFO_H
#define MXSLC_FUNCTIONINFO_H

#include "common.h"

namespace mxslc::reflection
{
    struct FunctionInfo
    {
        string name;
        string scope;

        bool operator==(const FunctionInfo& other) const { return name == other.name and scope == other.scope; }
        bool operator!=(const FunctionInfo& other) const { return not (*this == other); }
        bool operator<(const FunctionInfo& other) const { return name != other.name ? name < other.name : scope < other.scope; }
    };
}

#endif //MXSLC_FUNCTIONINFO_H
