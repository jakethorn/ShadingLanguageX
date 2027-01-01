//
// Created by jaket on 19/11/2026.
//

#include <algorithm>
#include <functional>

#include "gtest/gtest.h"

#include "common.h"
#include "CompileOptions.h"
#include "compile.h"
#include "reflection/reflect.h"
#include "runtime/Runtime.h"
#include "utils/container_utils.h"

using namespace mxslc;
using namespace mxslc::reflection;
using container_utils::contains;

namespace
{
    template<typename T>
    bool is_sorted_and_unique(const vector<T>& items)
    {
        return std::adjacent_find(items.begin(), items.end(), [](const T& a, const T& b) { return not (a < b); }) == items.end();
    }

    template<typename T>
    bool contains_name(const vector<T>& items, const string& name)
    {
        return std::any_of(items.begin(), items.end(), [&name](const T& item) { return item.name == name; });
    }
}

TEST(reflection_tests, test_get_keywords)
{
    const vector<string> keywords = get_keywords();

    EXPECT_TRUE(is_sorted_and_unique(keywords));
    EXPECT_TRUE(contains(keywords, "if"));
    EXPECT_TRUE(contains(keywords, "node"));
    EXPECT_TRUE(contains(keywords, "xor"));
    // true and false are literals, not keywords
    EXPECT_FALSE(contains(keywords, "true"));
}

TEST(reflection_tests, test_reflect_types)
{
    const vector<TypeInfo> types = reflect().types();

    EXPECT_TRUE(is_sorted_and_unique(types));
    // MaterialX type, stdlib alias and reserved type names
    EXPECT_TRUE(contains(types, TypeInfo{"vector3", "mtlx_stdlib"}));
    EXPECT_TRUE(contains(types, TypeInfo{"vec3", "mxsl_stdlib"}));
    EXPECT_TRUE(contains(types, TypeInfo{"BSDF", "mtlx_stdlib"}));
    EXPECT_TRUE(contains(types, TypeInfo{"void", "mxsl_stdlib"}));
    EXPECT_TRUE(contains(types, TypeInfo{"auto", "mxsl_stdlib"}));
    EXPECT_TRUE(contains(types, TypeInfo{"T", "mxsl_stdlib"}));
    EXPECT_FALSE(contains_name(types, "float3"));
}

TEST(reflection_tests, test_reflect_functions)
{
    const vector<FunctionInfo> functions = reflect().functions();

    EXPECT_TRUE(is_sorted_and_unique(functions));
    // MaterialX node and stdlib function
    EXPECT_TRUE(contains(functions, FunctionInfo{"standard_surface", "mtlx_stdlib"}));
    EXPECT_TRUE(contains(functions, FunctionInfo{"combine", "mxsl_stdlib"}));
    // keyword nodes and operator functions can't be called by name
    EXPECT_FALSE(contains_name(functions, "and"));
    EXPECT_FALSE(contains_name(functions, "out"));
    EXPECT_FALSE(contains_name(functions, "__add__"));
    EXPECT_FALSE(contains_name(functions, "sinh"));
}

TEST(reflection_tests, test_reflect_with_version)
{
    CompileOptions opts;
    opts.version = "1.38.10";

    const Reflection reflection = reflect(opts);

    // hextiledimage was added in 1.39
    EXPECT_FALSE(contains_name(reflection.functions(), "hextiledimage"));
    EXPECT_TRUE(contains(reflect().functions(), FunctionInfo{"hextiledimage", "mtlx_stdlib"}));
    EXPECT_TRUE(contains(reflection.types(), TypeInfo{"vec3", "mxsl_stdlib"}));
}

TEST(reflection_tests, test_reflect_user_types_and_functions)
{
    const string source = R"(
class Light
{
    vec3 pos;

    float brightness()
    {
        return 1.0;
    }
}

using Ray = {vec3 origin, vec3 dir};
using vector3 = float;

float add(float a, float b)
{
    return a - b;
}

float brighten(float x)
{
    return x * 2.0;
}

float brighten(float x, float scale)
{
    return x * scale;
}
)";

    const Reflection reflection = reflect(source);

    EXPECT_TRUE(contains(reflection.types(), TypeInfo{"Light", "global"}));
    EXPECT_TRUE(contains(reflection.types(), TypeInfo{"Ray", "global"}));
    // shadowing a MaterialX type in global scope keeps both scope entries
    EXPECT_TRUE(contains(reflection.types(), TypeInfo{"vector3", "global"}));
    EXPECT_TRUE(contains(reflection.types(), TypeInfo{"vector3", "mtlx_stdlib"}));
    EXPECT_TRUE(is_sorted_and_unique(reflection.types()));

    EXPECT_TRUE(contains(reflection.functions(), FunctionInfo{"brighten", "global"}));
    EXPECT_TRUE(contains(reflection.functions(), FunctionInfo{"brightness", "global"}));
    // overloading a MaterialX node in global scope keeps both scope entries,
    // while same-scope overloads (brighten) collapse to one entry
    EXPECT_TRUE(contains(reflection.functions(), FunctionInfo{"add", "global"}));
    EXPECT_TRUE(contains(reflection.functions(), FunctionInfo{"add", "mtlx_stdlib"}));
    EXPECT_TRUE(is_sorted_and_unique(reflection.functions()));
    EXPECT_FALSE(contains_name(reflect().functions(), "brighten"));
}

TEST(reflection_tests, test_compile_does_not_reflect)
{
    const Reflection& reflection = compile(string{"float x = 1.0;"}).reflection();

    EXPECT_TRUE(reflection.types().empty());
    EXPECT_TRUE(reflection.functions().empty());
}
