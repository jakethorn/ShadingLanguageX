//
// Created by jaket on 23/12/2026.
//

#include "utils/primitive_utils.h"

namespace mxslc::primitive_utils
{
    namespace
    {
        template<typename T>
        bool are_all_finite(const T& values)
        {
            return std::all_of(values.begin(), values.end(), [](const float value) { return std::isfinite(value); });
        }
    }

    bool is_finite(const Primitive& in)
    {
        return in.visit([](const auto& v) -> bool {
            IF_VISITED_TYPE_IS(float)
                return std::isfinite(v);
            else if constexpr (std::is_base_of_v<mx::VectorBase, VISITED_TYPE>)
                return are_all_finite(v);
            else if constexpr (std::is_base_of_v<mx::MatrixBase, VISITED_TYPE>)
                return std::all_of(v.begin(), v.end(), [](const auto& row) { return are_all_finite(row); });
            else
                return true;
        });
    }

    bool is_or_contains_zero(const Primitive& in)
    {
        return in.visit([](const auto& v) -> bool {
            if constexpr (std::is_arithmetic_v<VISITED_TYPE>)
                return v == VISITED_TYPE{};
            else if constexpr (std::is_base_of_v<mx::VectorBase, VISITED_TYPE>)
                return std::find(v.begin(), v.end(), 0.0f) != v.end();
            else if constexpr (std::is_base_of_v<mx::MatrixBase, VISITED_TYPE>)
                return v.getDeterminant() == 0.0f;
            else
                return false;
        });
    }
}
