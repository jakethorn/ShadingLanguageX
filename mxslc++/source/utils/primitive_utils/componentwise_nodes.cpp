//
// Created by jaket on 23/12/2026.
//

#include <cmath>

#include "utils/primitive_utils.h"

namespace mxslc::primitive_utils
{
    namespace
    {
        template<typename T, typename Func, typename... Ts>
        T map_vector_components(const Func& func, const Ts&... ins)
        {
            T out;
            for (size_t i = 0; i < T::numElements(); ++i)
                out[i] = func(ins[i]...);
            return out;
        }

        template<typename Func, typename... Primitives>
        Primitive map_components(const string& node_name, const Func& func, const Primitive& in, const Primitives&... others)
        {
            if (in.is_a<int>() or in.is_a<float>())
                return func(in.cast<float>(), others.template cast<float>()...);

#define MAP_VECTOR_IF(type) if (in.is_a<type>()) { return map_vector_components<type>(func, in.as<type>(), others.template cast<type>()...); }
            MAP_VECTOR_IF(mx::Vector2)
            MAP_VECTOR_IF(mx::Vector3)
            MAP_VECTOR_IF(mx::Vector4)
            MAP_VECTOR_IF(mx::Color3)
            MAP_VECTOR_IF(mx::Color4)
#undef MAP_VECTOR_IF

            throw type_error("Cannot " + node_name + " a value of type '" + in.type_name() + "'.");
        }

        float clamp_float(const float in, const float low, const float high)
        {
            return std::min(std::max(in, low), high);
        }

        float mix_float(const float fg, const float bg, const float amount)
        {
            return bg * (1.0f - amount) + fg * amount;
        }

        float smoothstep_float(const float in, const float low, const float high)
        {
            if (in >= high)
                return 1.0f;
            if (in <= low)
                return 0.0f;

            const float t = (in - low) / (high - low);
            return t * t * (3.0f - 2.0f * t);
        }
    }

    Primitive absval(const Primitive& in)
    {
        return map_components("absval", [](const float x) { return std::fabs(x); }, in);
    }

    Primitive sin(const Primitive& in)
    {
        return map_components("sin", [](const float x) { return std::sin(x); }, in);
    }

    Primitive cos(const Primitive& in)
    {
        return map_components("cos", [](const float x) { return std::cos(x); }, in);
    }

    Primitive sqrt(const Primitive& in)
    {
        return map_components("sqrt", [](const float x) { return std::sqrt(x); }, in);
    }

    Primitive exp(const Primitive& in)
    {
        return map_components("exp", [](const float x) { return std::exp(x); }, in);
    }

    Primitive min(const Primitive& in1, const Primitive& in2)
    {
        return map_components("min", [](const float x, const float y) { return std::min(x, y); }, in1, in2);
    }

    Primitive max(const Primitive& in1, const Primitive& in2)
    {
        return map_components("max", [](const float x, const float y) { return std::max(x, y); }, in1, in2);
    }

    Primitive clamp(const Primitive& in, const Primitive& low, const Primitive& high)
    {
        return map_components("clamp", clamp_float, in, low, high);
    }

    Primitive mix(const Primitive& fg, const Primitive& bg, const Primitive& amount)
    {
        return map_components("mix", mix_float, fg, bg, amount);
    }

    Primitive smoothstep(const Primitive& in, const Primitive& low, const Primitive& high)
    {
        return map_components("smoothstep", smoothstep_float, in, low, high);
    }
}
