//
// Created by jaket on 12/07/2026.
//

#include "gtest/gtest.h"
#include "Primitive.h"
#include "utils/primitive_utils.h"
#include "runtime/Type.h"

using namespace mxslc;

TEST(primitive_tests, test_combine)
{
    const Primitive a = primitive_utils::combine({0, 0}, Type::Vec2);
    ASSERT_TRUE(a.is_a<mx::Vector2>());

    const Primitive b = primitive_utils::combine({a, 0}, Type::Color3);
    ASSERT_TRUE(b.is_a<mx::Color3>());

    const Primitive c = primitive_utils::combine({0, b}, Type::Vec4);
    ASSERT_TRUE(c.is_a<mx::Vector4>());

    constexpr std::array<float, 2> z{0, 0};
    const Primitive d = primitive_utils::combine({z, z}, Type::Vec4);
    ASSERT_TRUE(d.is_a<mx::Vector4>());

    const Primitive e = primitive_utils::combine({0, mx::Vector2{}, 0}, Type::Vec4);
    ASSERT_TRUE(e.is_a<mx::Vector4>());

    const Primitive f = primitive_utils::combine({0, true, false, 7.0f}, Type::Color4);
    ASSERT_TRUE(f.is_a<mx::Color4>());
}

TEST(primitive_tests, test_combine_fails)
{
    ASSERT_THROW({
        const Primitive a = primitive_utils::combine({1.0f, "2.0f"}, Type::Vec2);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::combine({1.0f, mx::Vector4{}}, Type::Vec2);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::combine({0, 0, 0}, Type::Vec4);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::combine({0, 0, 0, 0, 0}, Type::Vec4);
    }, CompileError);
}

TEST(primitive_tests, test_separate)
{
    const vector<Primitive> a = primitive_utils::separate(mx::Vector2{1.0f, 2.0f});
    ASSERT_EQ(a.size(), 2);
    ASSERT_TRUE(a[0].is_a<float>());
    ASSERT_TRUE(a[1].is_a<float>());
    ASSERT_FLOAT_EQ(a[0].as<float>(), 1.0f);
    ASSERT_FLOAT_EQ(a[1].as<float>(), 2.0f);

    const vector<Primitive> b = primitive_utils::separate(mx::Color4{1.0f, 2.0f, 3.0f, 4.0f});
    ASSERT_EQ(b.size(), 4);
    ASSERT_TRUE(b[0].is_a<float>());
    ASSERT_TRUE(b[1].is_a<float>());
    ASSERT_TRUE(b[2].is_a<float>());
    ASSERT_TRUE(b[3].is_a<float>());
    ASSERT_FLOAT_EQ(b[0].as<float>(), 1.0f);
    ASSERT_FLOAT_EQ(b[1].as<float>(), 2.0f);
    ASSERT_FLOAT_EQ(b[2].as<float>(), 3.0f);
    ASSERT_FLOAT_EQ(b[3].as<float>(), 4.0f);
}

TEST(primitive_tests, test_separate_fails)
{
    ASSERT_THROW({
        const vector<Primitive> a = primitive_utils::separate(mx::Matrix33{});
    }, CompileError);

    ASSERT_THROW({
        const vector<Primitive> a = primitive_utils::separate(mx::Matrix44{});
    }, CompileError);

    ASSERT_THROW({
        const vector<Primitive> a = primitive_utils::separate("hello");
    }, CompileError);

    ASSERT_THROW({
        const vector<Primitive> a = primitive_utils::separate(1.0f);
    }, CompileError);

    ASSERT_THROW({
        const vector<Primitive> a = primitive_utils::separate(1);
    }, CompileError);

    ASSERT_THROW({
        const vector<Primitive> a = primitive_utils::separate(true);
    }, CompileError);
}

TEST(primitive_tests, test_convert)
{
#define ASSERT_IS_CONVERTABLE_TO_SELF(type) ASSERT_TRUE(primitive_utils::convert(type{}, Type::of<type>()).is_a<type>());
    FOR_EACH_PRIMITIVE_TYPE(ASSERT_IS_CONVERTABLE_TO_SELF, )
#undef ASSERT_IS_CASTABLE_TO_SELF

    const Primitive a = primitive_utils::convert(1.0f, Type::Vec3);
    ASSERT_TRUE(a.is_a<mx::Vector3>());
    ASSERT_FLOAT_EQ(a[0].as<float>(), 1.0f);
    ASSERT_FLOAT_EQ(a[1].as<float>(), 1.0f);
    ASSERT_FLOAT_EQ(a[2].as<float>(), 1.0f);

    const Primitive b = primitive_utils::convert(true, Type::Vec2);
    ASSERT_TRUE(b.is_a<mx::Vector2>());
    ASSERT_FLOAT_EQ(b[0].as<float>(), 1.0f);
    ASSERT_FLOAT_EQ(b[1].as<float>(), 1.0f);

    const Primitive c = primitive_utils::convert(0, Type::Bool);
    ASSERT_TRUE(c.is_a<bool>());
    ASSERT_FALSE(c.as<bool>());

    const Primitive d = primitive_utils::convert(mx::Vector4{}, Type::Vec3);
    ASSERT_TRUE(d.is_a<mx::Vector3>());

    const Primitive e = primitive_utils::convert(mx::Vector3{}, Type::Color3);
    ASSERT_TRUE(e.is_a<mx::Color3>());

    const Primitive f = primitive_utils::convert(mx::Color4{}, Type::Vec2);
    ASSERT_TRUE(f.is_a<mx::Vector2>());

    const Primitive g = primitive_utils::convert("hello", Type::Filename);
    ASSERT_TRUE(g.is_a<fs::path>());

    const Primitive h = primitive_utils::convert(fs::path{}, Type::String);
    ASSERT_TRUE(h.is_a<string>());
}

TEST(primitive_tests, test_convert_fails)
{
    ASSERT_THROW({
        const Primitive a = primitive_utils::convert("hello", Type::Int);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::convert(mx::Vector3{}, Type::Float);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::convert(mx::Vector2{}, Type::Int);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::convert(1, Type::String);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::convert(mx::Vector3{}, Type::Mat3);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::convert(mx::Matrix33{}, Type::Mat4);
    }, CompileError);
}

TEST(primitive_tests, test_extract)
{
    const float a = primitive_utils::extract(mx::Vector3{1, 2, 3}, 2).as<float>();
    ASSERT_FLOAT_EQ(a, 3);

    const float b = primitive_utils::extract(mx::Color4{0.75f, 0.5f, 1, 1}, 0).as<float>();
    ASSERT_FLOAT_EQ(b, 0.75f);

    const Primitive c = primitive_utils::extract(mx::Matrix33{}, 1);
    ASSERT_TRUE(c.is_a<mx::Vector3>());
}

TEST(primitive_tests, test_extract_fails)
{
    ASSERT_THROW({
        const Primitive a = primitive_utils::extract("hello", 2);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::extract(true, 0);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::extract(3.0f, 0);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::extract(mx::Vector3{}, 0).as<int>();
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::extract(mx::Color3{}, 0).as<mx::Vector3>();
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::extract(mx::Matrix44{}, 0).as<mx::Vector3>();
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::extract(mx::Vector2{}, 2);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::extract(mx::Matrix44{}, 10);
    }, CompileError);
}

TEST(primitive_tests, test_switch)
{
    const int a = primitive_utils::switch_({5, 3, 7}, 2).as<int>();
    ASSERT_EQ(a, 7);

    const float b = primitive_utils::switch_({0.75f, 0.5f, 1, 1}, 1).as<float>();
    ASSERT_FLOAT_EQ(b, 0.5f);

    const int c = primitive_utils::switch_({Primitive{}, 3, 7}, 0).as<int>();
    ASSERT_EQ(c, 0);

    const Primitive d = primitive_utils::switch_({Primitive{}}, 0, Type::Int);
    ASSERT_EQ(d, 0);
}

TEST(primitive_tests, test_switch_fails)
{
    ASSERT_THROW({
        const Primitive a = primitive_utils::switch_({5, 3, 7}, 5);
    }, CompileError);

    ASSERT_THROW({
        const Primitive a = primitive_utils::switch_({Primitive{}}, 0);
    }, CompileError);
}

TEST(primitive_tests, test_modulo)
{
    ASSERT_FLOAT_EQ(primitive_utils::modulo(5.5f, 2.0f).as<float>(), 1.5f);

    // the result has the sign of the divisor, as in the shader languages
    ASSERT_FLOAT_EQ(primitive_utils::modulo(-5.5f, 2.0f).as<float>(), 0.5f);
    ASSERT_FLOAT_EQ(primitive_utils::modulo(5.5f, -2.0f).as<float>(), -0.5f);
    ASSERT_FLOAT_EQ(primitive_utils::modulo(-5.5f, -2.0f).as<float>(), -1.5f);

    ASSERT_EQ(primitive_utils::modulo(5, 3).as<int>(), 2);
    ASSERT_EQ(primitive_utils::modulo(-5, 3).as<int>(), 1);
    ASSERT_EQ(primitive_utils::modulo(5, -3).as<int>(), -1);
    ASSERT_EQ(primitive_utils::modulo(-6, 3).as<int>(), 0);

    const Primitive a = primitive_utils::modulo(mx::Vector2{-0.25f, 1.25f}, 1.0f);
    ASSERT_EQ(a.as<mx::Vector2>(), mx::Vector2(0.75f, 0.25f));
}

TEST(primitive_tests, test_division_by_zero)
{
    const mx::Vector3 v{1.0f, 2.0f, 3.0f};
    const mx::Color4 c{1.0f, 2.0f, 3.0f, 4.0f};

    ASSERT_THROW(primitive_utils::divide(true, false), CompileError);
    ASSERT_THROW(primitive_utils::divide(1, 0), CompileError);
    ASSERT_THROW(primitive_utils::divide(1.0f, 0.0f), CompileError);
    ASSERT_THROW(primitive_utils::divide(1.0f, 0), CompileError);
    ASSERT_THROW(primitive_utils::divide(v, 0.0f), CompileError);
    ASSERT_THROW(primitive_utils::divide(c, mx::Color4{}), CompileError);

    ASSERT_THROW(primitive_utils::modulo(1, 0), CompileError);
    ASSERT_THROW(primitive_utils::modulo(1.0f, 0.0f), CompileError);
    ASSERT_THROW(primitive_utils::modulo(v, 0.0f), CompileError);

    // one zero component is enough
    ASSERT_THROW(primitive_utils::divide(v, mx::Vector3{1.0f, 0.0f, 1.0f}), CompileError);

    // dividing by a matrix multiplies by its inverse, which singular matrices don't have
    ASSERT_THROW(primitive_utils::divide(mx::Matrix33::IDENTITY, mx::Matrix33{1, 2, 3, 2, 4, 6, 7, 8, 9}), CompileError);
    ASSERT_NO_THROW(primitive_utils::divide(mx::Matrix44::IDENTITY, mx::Matrix44::IDENTITY));

    ASSERT_NO_THROW(primitive_utils::divide(0.0f, 1.0f));
}

TEST(primitive_tests, test_fract)
{
    ASSERT_FLOAT_EQ(primitive_utils::fract(2.25f).as<float>(), 0.25f);
    ASSERT_FLOAT_EQ(primitive_utils::fract(-2.0f).as<float>(), 0.0f);

    // negative values wrap around, as in the shader languages
    ASSERT_FLOAT_EQ(primitive_utils::fract(-0.25f).as<float>(), 0.75f);

    const Primitive a = primitive_utils::fract(mx::Vector3{1.5f, -0.25f, -3.5f});
    ASSERT_EQ(a.as<mx::Vector3>(), mx::Vector3(0.5f, 0.75f, 0.5f));
}

TEST(primitive_tests, test_componentwise_nodes)
{
    ASSERT_FLOAT_EQ(primitive_utils::absval(-2.5f).as<float>(), 2.5f);
    ASSERT_FLOAT_EQ(primitive_utils::sin(0.5f).as<float>(), 0.47942554f);
    ASSERT_FLOAT_EQ(primitive_utils::cos(0.5f).as<float>(), 0.87758256f);
    ASSERT_FLOAT_EQ(primitive_utils::sqrt(6.25f).as<float>(), 2.5f);
    ASSERT_FLOAT_EQ(primitive_utils::exp(1.0f).as<float>(), 2.7182818f);
    ASSERT_FLOAT_EQ(primitive_utils::min(1.0f, 2.0f).as<float>(), 1.0f);
    ASSERT_FLOAT_EQ(primitive_utils::max(1.0f, 2.0f).as<float>(), 2.0f);

    const Primitive a = primitive_utils::absval(mx::Color3{-1.0f, 2.0f, -3.0f});
    ASSERT_EQ(a.as<mx::Color3>(), mx::Color3(1.0f, 2.0f, 3.0f));

    const Primitive b = primitive_utils::min(mx::Vector3{1.0f, 5.0f, 3.0f}, mx::Vector3{4.0f, 2.0f, 6.0f});
    ASSERT_EQ(b.as<mx::Vector3>(), mx::Vector3(1.0f, 2.0f, 3.0f));

    // the second input can be a float
    const Primitive c = primitive_utils::max(mx::Vector3{1.0f, 5.0f, 3.0f}, 4.0f);
    ASSERT_EQ(c.as<mx::Vector3>(), mx::Vector3(4.0f, 5.0f, 4.0f));

    const Primitive d = primitive_utils::min(3, 2);
    ASSERT_FLOAT_EQ(d.as<float>(), 2.0f);
}

TEST(primitive_tests, test_componentwise_nodes_fail)
{
    ASSERT_THROW(primitive_utils::sin("hello"), CompileError);
    ASSERT_THROW(primitive_utils::absval(mx::Matrix33{}), CompileError);
    ASSERT_THROW(primitive_utils::min(1.0f, mx::Vector2{}), CompileError);
    ASSERT_THROW(primitive_utils::max(mx::Vector2{}, mx::Vector3{}), CompileError);
}

TEST(primitive_tests, test_clamp)
{
    ASSERT_FLOAT_EQ(primitive_utils::clamp(-1.0f, 0.0f, 1.0f).as<float>(), 0.0f);
    ASSERT_FLOAT_EQ(primitive_utils::clamp(0.25f, 0.0f, 1.0f).as<float>(), 0.25f);
    ASSERT_FLOAT_EQ(primitive_utils::clamp(2.0f, 0.0f, 1.0f).as<float>(), 1.0f);

    const Primitive a = primitive_utils::clamp(mx::Vector3{-1.0f, 0.5f, 2.0f}, 0.0f, 1.0f);
    ASSERT_EQ(a.as<mx::Vector3>(), mx::Vector3(0.0f, 0.5f, 1.0f));
}

TEST(primitive_tests, test_mix)
{
    // fg is the first input, so an amount of 1 gives fg
    ASSERT_FLOAT_EQ(primitive_utils::mix(10.0f, 20.0f, 0.0f).as<float>(), 20.0f);
    ASSERT_FLOAT_EQ(primitive_utils::mix(10.0f, 20.0f, 0.25f).as<float>(), 17.5f);
    ASSERT_FLOAT_EQ(primitive_utils::mix(10.0f, 20.0f, 1.0f).as<float>(), 10.0f);

    const mx::Color3 fg{1.0f, 1.0f, 1.0f};
    const mx::Color3 bg{0.0f, 0.0f, 0.0f};
    ASSERT_EQ(primitive_utils::mix(fg, bg, 0.5f).as<mx::Color3>(), mx::Color3(0.5f, 0.5f, 0.5f));

    // the amount can also be set per channel
    const mx::Color3 amount{0.0f, 0.5f, 1.0f};
    ASSERT_EQ(primitive_utils::mix(fg, bg, amount).as<mx::Color3>(), amount);
}

TEST(primitive_tests, test_smoothstep)
{
    ASSERT_FLOAT_EQ(primitive_utils::smoothstep(1.0f, 2.0f, 4.0f).as<float>(), 0.0f);
    ASSERT_FLOAT_EQ(primitive_utils::smoothstep(2.5f, 2.0f, 4.0f).as<float>(), 0.15625f);
    ASSERT_FLOAT_EQ(primitive_utils::smoothstep(3.0f, 2.0f, 4.0f).as<float>(), 0.5f);
    ASSERT_FLOAT_EQ(primitive_utils::smoothstep(5.0f, 2.0f, 4.0f).as<float>(), 1.0f);

    // low == high is a step instead of a division by zero
    ASSERT_FLOAT_EQ(primitive_utils::smoothstep(1.0f, 2.0f, 2.0f).as<float>(), 0.0f);
    ASSERT_FLOAT_EQ(primitive_utils::smoothstep(2.0f, 2.0f, 2.0f).as<float>(), 1.0f);

    const Primitive a = primitive_utils::smoothstep(mx::Vector3{0.0f, 0.5f, 1.0f}, 0.0f, 1.0f);
    ASSERT_EQ(a.as<mx::Vector3>(), mx::Vector3(0.0f, 0.5f, 1.0f));
}

TEST(primitive_tests, test_vector_nodes)
{
    ASSERT_FLOAT_EQ(primitive_utils::magnitude(mx::Vector2{3.0f, 4.0f}).as<float>(), 5.0f);
    ASSERT_FLOAT_EQ(primitive_utils::distance(mx::Vector3{1.0f, 1.0f, 1.0f}, mx::Vector3{1.0f, 4.0f, 5.0f}).as<float>(), 5.0f);

    const mx::Vector4 a = primitive_utils::normalize(mx::Vector4{0.0f, 3.0f, 0.0f, 4.0f}).as<mx::Vector4>();
    ASSERT_FLOAT_EQ(a[0], 0.0f);
    ASSERT_FLOAT_EQ(a[1], 0.6f);
    ASSERT_FLOAT_EQ(a[2], 0.0f);
    ASSERT_FLOAT_EQ(a[3], 0.8f);
}

TEST(primitive_tests, test_vector_nodes_fail)
{
    ASSERT_THROW(primitive_utils::magnitude(1.0f), CompileError);
    ASSERT_THROW(primitive_utils::normalize(mx::Color3{}), CompileError);
    ASSERT_THROW(primitive_utils::distance(1.0f, 2.0f), CompileError);
}
