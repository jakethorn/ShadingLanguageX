//
// Created by mxslc contributors
//

#ifndef MXSLC_TYPEINFO_H
#define MXSLC_TYPEINFO_H

#include "common.h"

namespace mxslc::reflection
{
    struct TypeInfo
    {
        string name;
        string scope;

        bool operator==(const TypeInfo& other) const { return name == other.name and scope == other.scope; }
        bool operator!=(const TypeInfo& other) const { return not (*this == other); }
        bool operator<(const TypeInfo& other) const { return name != other.name ? name < other.name : scope < other.scope; }
    };
}

#endif //MXSLC_TYPEINFO_H
