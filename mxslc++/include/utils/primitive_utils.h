//
// Created by jaket on 11/07/2026.
//

#ifndef MXSLC_PRIMITIVE_UTILS_H
#define MXSLC_PRIMITIVE_UTILS_H

#include "Primitive.h"
#include "runtime/Type.h"

namespace mxslc::primitive_utils
{
    // binary arithmetic operators
    Primitive add(const Primitive& in1, const Primitive& in2);
    Primitive subtract(const Primitive& in1, const Primitive& in2);
    Primitive multiply(const Primitive& in1, const Primitive& in2);
    Primitive divide(const Primitive& in1, const Primitive& in2);
    Primitive modulo(const Primitive& in1, const Primitive& in2);
    Primitive power(const Primitive& in1, const Primitive& in2);

    // binary logical operators
    Primitive logical_and(const Primitive& in1, const Primitive& in2);
    Primitive logical_or(const Primitive& in1, const Primitive& in2);
    Primitive logical_xor(const Primitive& in1, const Primitive& in2);

    // binary comparison operators
    Primitive equal(const Primitive& in1, const Primitive& in2);
    Primitive not_equal(const Primitive& in1, const Primitive& in2);
    Primitive greater(const Primitive& in1, const Primitive& in2);
    Primitive less(const Primitive& in1, const Primitive& in2);
    Primitive greater_equal(const Primitive& in1, const Primitive& in2);
    Primitive less_equal(const Primitive& in1, const Primitive& in2);

    // unary operators
    Primitive positive(const Primitive& in);
    Primitive negative(const Primitive& in);
    Primitive logical_not(const Primitive& in);

    // math nodes
    Primitive fract(const Primitive& in);
    Primitive absval(const Primitive& in);
    Primitive sin(const Primitive& in);
    Primitive cos(const Primitive& in);
    Primitive tan(const Primitive& in);
    Primitive asin(const Primitive& in);
    Primitive acos(const Primitive& in);
    Primitive atan2(const Primitive& iny, const Primitive& inx);
    Primitive sqrt(const Primitive& in);
    Primitive exp(const Primitive& in);
    Primitive ln(const Primitive& in);
    Primitive sign(const Primitive& in);
    Primitive safepower(const Primitive& in1, const Primitive& in2);
    Primitive trianglewave(const Primitive& in);
    Primitive min(const Primitive& in1, const Primitive& in2);
    Primitive max(const Primitive& in1, const Primitive& in2);
    Primitive clamp(const Primitive& in, const Primitive& low, const Primitive& high);
    Primitive mix(const Primitive& fg, const Primitive& bg, const Primitive& amount);
    Primitive smoothstep(const Primitive& in, const Primitive& low, const Primitive& high);
    Primitive contrast(const Primitive& in, const Primitive& amount, const Primitive& pivot);
    Primitive remap(const Primitive& in, const Primitive& inlow, const Primitive& inhigh, const Primitive& outlow, const Primitive& outhigh);

    // vector nodes
    Primitive dotproduct(const Primitive& in1, const Primitive& in2);
    Primitive magnitude(const Primitive& in);
    Primitive distance(const Primitive& in1, const Primitive& in2);
    Primitive normalize(const Primitive& in);
    Primitive crossproduct(const Primitive& in1, const Primitive& in2);
    Primitive mincomponent(const Primitive& in);
    Primitive maxcomponent(const Primitive& in);

    // matrix nodes
    Primitive transpose(const Primitive& in);
    Primitive determinant(const Primitive& in);

    // conditional nodes
    Primitive ifequal(const Primitive& value1, const Primitive& value2);
    Primitive ifequal(const Primitive& value1, const Primitive& value2, const Primitive& in1, const Primitive& in2);
    Primitive switch_(const vector<Primitive>& ins, const Primitive& which, const TypePtr& type = nullptr);

    // materialx nodes
    Primitive constant(const Primitive& value, const TypePtr& type = nullptr);

    Primitive combine2(const Primitive& in1, const Primitive& in2, const TypePtr& type);
    Primitive combine3(const Primitive& in1, const Primitive& in2, const Primitive& in3, const TypePtr& type);
    Primitive combine4(const Primitive& in1, const Primitive& in2, const Primitive& in3, const Primitive& in4, const TypePtr& type);
    Primitive combine(const vector<Primitive>& in, const TypePtr& type);

    Primitive convert(const Primitive& in, const TypePtr& type);
    Primitive extract(const Primitive& in, const Primitive& index);
    Primitive invert(const Primitive& in1, const Primitive& amount);

    std::array<Primitive, 2> separate2(const Primitive& in);
    std::array<Primitive, 3> separate3(const Primitive& in);
    std::array<Primitive, 4> separate4(const Primitive& in);
    vector<Primitive> separate(const Primitive& in);

    Primitive floor(const Primitive& in, const TypePtr& type = nullptr);
    Primitive ceil(const Primitive& in, const TypePtr& type = nullptr);
    Primitive round(const Primitive& in, const TypePtr& type = nullptr);

    template<typename T>
    T floor(const Primitive& in)
    {
        return floor(in, Type::of<T>()).template as<T>();
    }

    template<typename T>
    T ceil(const Primitive& in)
    {
        return ceil(in, Type::of<T>()).template as<T>();
    }

    template<typename T>
    T round(const Primitive& in)
    {
        return round(in, Type::of<T>()).template as<T>();
    }

    // TODO: Add tests to primitive_utils_tests.cpp for creatematrix and invertmatrix
    Primitive creatematrix(const Primitive& in1, const Primitive& in2, const Primitive& in3, const TypePtr& type = nullptr);
    Primitive creatematrix(const Primitive& in1, const Primitive& in2, const Primitive& in3, const Primitive& in4);
    Primitive invertmatrix(const Primitive& in);

    // non-materialx functions
    // fs::path functions
    Primitive exists(const Primitive& path);
    Primitive is_dir(const Primitive& path);
    Primitive is_file(const Primitive& path);

    // validation functions
    bool is_finite(const Primitive& in);
    bool is_or_contains_zero(const Primitive& in);
}

#endif //MXSLC_PRIMITIVE_UTILS_H
