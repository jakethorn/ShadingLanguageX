//
// Created by jaket on 28/10/2026.
//

#include "gtest/gtest.h"
#include <string>

#include "compile.h"
#include "utils/data_utils.h"

using std::string;

TEST(compile_api_tests, test_compile_to_string)
{
    string result = mxslc::compile_to_string("float f = 1 + 1;"s);
}
