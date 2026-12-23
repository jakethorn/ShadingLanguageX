//
// Created by jaket on 23/12/2026.
//

#include <algorithm>

#include "utils/primitive_utils.h"

namespace mxslc::primitive_utils
{
    namespace
    {
        vector<float> get_components(const string& node_name, const Primitive& in)
        {
            return in.visit([&](const auto& v) -> vector<float> {
                if constexpr (std::is_base_of_v<mx::VectorBase, VISITED_TYPE>)
                    return {v.begin(), v.end()};
                else
                    throw type_error("Cannot " + node_name + " a value of type '" + in.type_name() + "'.");
            });
        }
    }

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

    Primitive crossproduct(const Primitive& in1, const Primitive& in2)
    {
        if (in1.is_a<mx::Vector3>() and in2.is_a<mx::Vector3>())
            return in1.as<mx::Vector3>().cross(in2.as<mx::Vector3>());

        throw type_error("Cannot crossproduct values of type '" + in1.type_name() + "' and '" + in2.type_name() + "'.");
    }

    Primitive mincomponent(const Primitive& in)
    {
        const vector<float> components = get_components("mincomponent", in);
        return *std::min_element(components.begin(), components.end());
    }

    Primitive maxcomponent(const Primitive& in)
    {
        const vector<float> components = get_components("maxcomponent", in);
        return *std::max_element(components.begin(), components.end());
    }
}
