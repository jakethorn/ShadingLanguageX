//
// Created by jaket on 23/12/2026.
//

#include <cmath>

#include "error_handling/error_messages.h"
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

        float sign_float(const float x)
        {
            if (x > 0.0f)
                return 1.0f;
            if (x < 0.0f)
                return -1.0f;
            return 0.0f;
        }

        float safepower_float(const float x, const float y)
        {
            return sign_float(x) * std::pow(std::fabs(x), y);
        }

        float trianglewave_float(const float x)
        {
            const float t = std::fabs(x);
            return 0.5f - std::fabs(t - std::floor(t) - 0.5f);
        }

        float contrast_float(const float in, const float amount, const float pivot)
        {
            return (in - pivot) * amount + pivot;
        }

        float remap_float(const float in, const float inlow, const float inhigh, const float outlow, const float outhigh)
        {
            return outlow + (in - inlow) * (outhigh - outlow) / (inhigh - inlow);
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

    Primitive tan(const Primitive& in)
    {
        return map_components("tan", [](const float x) { return std::tan(x); }, in);
    }

    Primitive asin(const Primitive& in)
    {
        return map_components("asin", [](const float x) { return std::asin(x); }, in);
    }

    Primitive acos(const Primitive& in)
    {
        return map_components("acos", [](const float x) { return std::acos(x); }, in);
    }

    Primitive atan2(const Primitive& iny, const Primitive& inx)
    {
        return map_components("atan2", [](const float y, const float x) { return std::atan2(y, x); }, iny, inx);
    }

    Primitive sqrt(const Primitive& in)
    {
        return map_components("sqrt", [](const float x) { return std::sqrt(x); }, in);
    }

    Primitive exp(const Primitive& in)
    {
        return map_components("exp", [](const float x) { return std::exp(x); }, in);
    }

    Primitive ln(const Primitive& in)
    {
        return map_components("ln", [](const float x) { return std::log(x); }, in);
    }

    Primitive sign(const Primitive& in)
    {
        return map_components("sign", sign_float, in);
    }

    Primitive safepower(const Primitive& in1, const Primitive& in2)
    {
        return map_components("safepower", safepower_float, in1, in2);
    }

    Primitive trianglewave(const Primitive& in)
    {
        return map_components("trianglewave", trianglewave_float, in);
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

    Primitive contrast(const Primitive& in, const Primitive& amount, const Primitive& pivot)
    {
        return map_components("contrast", contrast_float, in, amount, pivot);
    }

    Primitive remap(const Primitive& in, const Primitive& inlow, const Primitive& inhigh, const Primitive& outlow, const Primitive& outhigh)
    {
        if (is_or_contains_zero(subtract(inhigh, inlow)))
            throw divide_by_zero_error();

        return map_components("remap", remap_float, in, inlow, inhigh, outlow, outhigh);
    }
}
