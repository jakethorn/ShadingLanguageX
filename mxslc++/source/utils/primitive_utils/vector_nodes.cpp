//
// Created by jaket on 23/12/2026.
//

#include "utils/primitive_utils.h"

namespace mxslc::primitive_utils
{
    Primitive magnitude(const Primitive& in)
    {
#define MAGNITUDE_IF(type) if (in.is_a<type>()) { return in.as<type>().getMagnitude(); }
        MAGNITUDE_IF(mx::Vector2)
        MAGNITUDE_IF(mx::Vector3)
        MAGNITUDE_IF(mx::Vector4)
#undef MAGNITUDE_IF

        throw type_error("Cannot magnitude a value of type '" + in.type_name() + "'.");
    }

    Primitive distance(const Primitive& in1, const Primitive& in2)
    {
        return magnitude(subtract(in1, in2));
    }

    Primitive normalize(const Primitive& in)
    {
#define NORMALIZE_IF(type) if (in.is_a<type>()) { return in.as<type>().getNormalized(); }
        NORMALIZE_IF(mx::Vector2)
        NORMALIZE_IF(mx::Vector3)
        NORMALIZE_IF(mx::Vector4)
#undef NORMALIZE_IF

        throw type_error("Cannot normalize a value of type '" + in.type_name() + "'.");
    }
}
