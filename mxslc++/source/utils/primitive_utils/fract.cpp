//
// Created by jaket on 26/08/2026.
//

#include "utils/primitive_utils.h"

namespace mxslc::primitive_utils
{
    namespace
    {
        float fract_float(const float x)
        {
            return x - std::floor(x);
        }

        template<typename T>
        T fract_vec(const Primitive& in)
        {
            T v = in.as<T>();
            for (size_t i = 0; i < T::numElements(); i++)
            {
                v[i] = fract_float(v[i]);
            }
            return v;
        }
    }

    Primitive fract(const Primitive& in)
    {
        if (in.is_a<float>())
            return fract_float(in.as<float>());

#define FRACT_VEC_IF(type) if (in.is_a<type>()) { return fract_vec<type>(in); }
        FRACT_VEC_IF(mx::Vector2)
        FRACT_VEC_IF(mx::Vector3)
        FRACT_VEC_IF(mx::Vector4)
        FRACT_VEC_IF(mx::Color3)
        FRACT_VEC_IF(mx::Color4)
#undef FRACT_VEC_IF

        throw type_error("Cannot fract a value of type '" + in.type_name() + "'.");
    }
}
