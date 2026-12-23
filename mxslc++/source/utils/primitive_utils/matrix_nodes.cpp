//
// Created by jaket on 23/12/2026.
//

#include "utils/primitive_utils.h"

namespace mxslc::primitive_utils
{
    Primitive transpose(const Primitive& in)
    {
        if (in.is_a<mx::Matrix33>())
            return in.as<mx::Matrix33>().getTranspose();
        if (in.is_a<mx::Matrix44>())
            return in.as<mx::Matrix44>().getTranspose();

        throw type_error("Cannot transpose a value of type '" + in.type_name() + "'.");
    }

    Primitive determinant(const Primitive& in)
    {
        if (in.is_a<mx::Matrix33>())
            return in.as<mx::Matrix33>().getDeterminant();
        if (in.is_a<mx::Matrix44>())
            return in.as<mx::Matrix44>().getDeterminant();

        throw type_error("Cannot determinant a value of type '" + in.type_name() + "'.");
    }
}
