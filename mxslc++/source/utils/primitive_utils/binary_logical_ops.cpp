//
// Created by jaket on 11/07/2026.
//

#include "error_handling/error_messages.h"
#include "utils/primitive_utils.h"
#include "runtime/Type.h"

namespace mxslc::primitive_utils
{
    Primitive logical_and(const Primitive& in1, const Primitive& in2)
    {
        if (in1.is_castable_to<bool>() and in2.is_castable_to<bool>())
            return in1.cast<bool>() and in2.cast<bool>();

        throw binary_op_error("and", in1.type_name(), in2.type_name());
    }

    Primitive logical_or(const Primitive& in1, const Primitive& in2)
    {
        if (in1.is_castable_to<bool>() and in2.is_castable_to<bool>())
            return in1.cast<bool>() or in2.cast<bool>();

        throw binary_op_error("or", in1.type_name(), in2.type_name());
    }

    Primitive logical_xor(const Primitive& in1, const Primitive& in2)
    {
        if (in1.is_castable_to<bool>() and in2.is_castable_to<bool>())
            return static_cast<bool>(in1.cast<bool>() xor in2.cast<bool>());

        throw binary_op_error("xor", in1.type_name(), in2.type_name());
    }
}
