//
// Created by jaket on 15/07/2026.
//

#include <gtest/gtest.h>
#include "Primitive.h"

using namespace mxslc;

// --- Arithmetic Operators ---

TEST(primitive_tests, bool_to_string)
{
    ASSERT_EQ(Primitive{true}.to_string(), "true");
    ASSERT_EQ(Primitive{false}.to_string(), "false");
}

TEST(primitive_tests, int_to_string)
{
    ASSERT_EQ(Primitive{0}.to_string(), "0");
    ASSERT_EQ(Primitive{1}.to_string(), "1");
    ASSERT_EQ(Primitive{7000}.to_string(), "7000");
}

TEST(primitive_tests, string_to_string)
{
    ASSERT_EQ(Primitive{""}.to_string(), "\"\"");
    ASSERT_EQ(Primitive{"hello"}.to_string(), "\"hello\"");
}

TEST(primitive_tests, filename_to_string)
{
    ASSERT_EQ(Primitive{fs::path{"image.png"}}.to_string(), "\"image.png\"f");
}

TEST(primitive_tests, vec2_to_string)
{
    ASSERT_EQ(Primitive{mx::Vector2{}}.to_string(), "vec2{0.0, 0.0}");
}

TEST(primitive_tests, vec3_to_string)
{
    ASSERT_EQ(Primitive{mx::Vector3{}}.to_string(), "vec3{0.0, 0.0, 0.0}");
}

TEST(primitive_tests, vec4_to_string)
{
    ASSERT_EQ(Primitive{mx::Vector4{}}.to_string(), "vec4{0.0, 0.0, 0.0, 0.0}");
}

TEST(primitive_tests, mat3_to_string)
{
    const mx::Matrix33 m{1, 2, 3, 4, 5, 6, 7, 8, 9};
    ASSERT_EQ(Primitive{m}.to_string(), "mat3{vec3{1.0, 2.0, 3.0}, vec3{4.0, 5.0, 6.0}, vec3{7.0, 8.0, 9.0}}");
}

TEST(primitive_tests, mat4_to_string)
{
    const mx::Matrix44 m{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    ASSERT_EQ(Primitive{m}.to_string(), "mat4{vec4{1.0, 2.0, 3.0, 4.0}, vec4{5.0, 6.0, 7.0, 8.0}, vec4{9.0, 10.0, 11.0, 12.0}, vec4{13.0, 14.0, 15.0, 16.0}}");
}
