//
// Created by jaket on 10/04/2026.
//

#include "serialize/serialize_constexpr.h"

#include <algorithm>
#include <cassert>

#include "runtime/Function.h"
#include "runtime/interface.h"
#include "runtime/Runtime.h"
#include "utils/primitive_utils.h"
#include "runtime/Type.h"
#include "runtime/variables/Variable.h"
#include "serialize/serialize_constexpr_wrapper.h"
#include "utils/container_utils.h"

namespace mxslc::serialize
{
    using container_utils::contains;
    using serialize_utils::constexpr_func;
    using serialize_utils::wrap;
    using serialize_utils::wrap_creatematrix;
    using serialize_utils::wrap_switch;
    using serialize_utils::wrap_conditional_node;

    namespace
    {
        using OneWType = Primitive (*)(const Primitive&, const TypePtr&);

        const unordered_map<string, constexpr_func> CONSTEXPR_FUNCS {
            {"add", wrap(primitive_utils::add)},
            {"subtract", wrap(primitive_utils::subtract)},
            {"multiply", wrap(primitive_utils::multiply)},
            {"divide", wrap(primitive_utils::divide)},
            {"modulo", wrap(primitive_utils::modulo)},
            {"power", wrap(primitive_utils::power)},
            {"not", wrap(primitive_utils::logical_not)},
            {"and", wrap(primitive_utils::logical_and)},
            {"or", wrap(primitive_utils::logical_or)},
            {"xor", wrap(primitive_utils::logical_xor)},
            {"ifequal", wrap_conditional_node(primitive_utils::equal)},
            {"ifgreater", wrap_conditional_node(primitive_utils::greater)},
            {"ifgreatereq", wrap_conditional_node(primitive_utils::greater_equal)},
            {"constant", wrap(primitive_utils::constant)},
            {"combine2", wrap(primitive_utils::combine2)},
            {"combine3", wrap(primitive_utils::combine3)},
            {"combine4", wrap(primitive_utils::combine4)},
            {"separate2", wrap(primitive_utils::separate)},
            {"separate3", wrap(primitive_utils::separate)},
            {"separate4", wrap(primitive_utils::separate)},
            {"convert", wrap(primitive_utils::convert)},
            {"extract", wrap(primitive_utils::extract)},
            {"invert", wrap(primitive_utils::invert)},
            {"creatematrix", wrap_creatematrix()},
            {"invertmatrix", wrap(primitive_utils::invertmatrix)},
            {"switch", wrap_switch()},
            {"fract", wrap(primitive_utils::fract)},
            {"dotproduct", wrap(primitive_utils::dotproduct)},
            {"floor", wrap(static_cast<OneWType>(primitive_utils::floor))},
            {"ceil", wrap(static_cast<OneWType>(primitive_utils::ceil))},
            {"round", wrap(static_cast<OneWType>(primitive_utils::round))},
            {"absval", wrap(primitive_utils::absval)},
            {"sin", wrap(primitive_utils::sin)},
            {"cos", wrap(primitive_utils::cos)},
            {"tan", wrap(primitive_utils::tan)},
            {"asin", wrap(primitive_utils::asin)},
            {"acos", wrap(primitive_utils::acos)},
            {"atan2", wrap(primitive_utils::atan2)},
            {"sqrt", wrap(primitive_utils::sqrt)},
            {"exp", wrap(primitive_utils::exp)},
            {"ln", wrap(primitive_utils::ln)},
            {"sign", wrap(primitive_utils::sign)},
            {"safepower", wrap(primitive_utils::safepower)},
            {"trianglewave", wrap(primitive_utils::trianglewave)},
            {"min", wrap(primitive_utils::min)},
            {"max", wrap(primitive_utils::max)},
            {"clamp", wrap(primitive_utils::clamp)},
            {"mix", wrap(primitive_utils::mix)},
            {"smoothstep", wrap(primitive_utils::smoothstep)},
            {"contrast", wrap(primitive_utils::contrast)},
            {"remap", wrap(primitive_utils::remap)},
            {"magnitude", wrap(primitive_utils::magnitude)},
            {"distance", wrap(primitive_utils::distance)},
            {"normalize", wrap(primitive_utils::normalize)},
            {"crossproduct", wrap(primitive_utils::crossproduct)},
            {"mincomponent", wrap(primitive_utils::mincomponent)},
            {"maxcomponent", wrap(primitive_utils::maxcomponent)},
            {"transpose", wrap(primitive_utils::transpose)},
            {"determinant", wrap(primitive_utils::determinant)},
        };

        bool is_materialx_node(const FuncPtr& func)
        {
            const mx::NodeDefPtr node_def = func->node_def();
            return node_def and node_def == Runtime::get().materialx_library()->getNodeDef(node_def->getName());
        }

        bool is_constexpr(const FuncPtr& func, const ParameterValues& input_values, vector<Primitive>& comptime_values)
        {
            if (not is_materialx_node(func) or not contains(CONSTEXPR_FUNCS, func->name()))
                return false;

            for (const auto& [param, input_value] : input_values)
            {
                if (input_value->is_compile_time())
                {
                    Primitive value = input_value->compile_time_value();
                    if (value.is_null())
                    {
                        value = Primitive{
                            func->node_def()->getInput(param.name())->getValue()
                        };
                    }

                    comptime_values.push_back(std::move(value));
                }
                else
                {
                    return false;
                }
            }

            return true;
        }

        bool is_constexpr(const string& category, const ArgumentValues& input_values, vector<Primitive>& comptime_values)
        {
            if (not contains(CONSTEXPR_FUNCS, category))
                return false;

            for (const auto& [arg, input_value] : input_values)
            {
                if (input_value->is_compile_time())
                    comptime_values.push_back(input_value->compile_time_value());
                else
                    return false;
            }

            return true;
        }

        bool is_finite(const VarPtr& value)
        {
            if (value->has_value())
                return primitive_utils::is_finite(value->compile_time_value());

            const vector<VarPtr>& children = value->children();
            return std::all_of(children.begin(), children.end(), is_finite);
        }
    }

    VarPtr serialize_constexpr(const FuncPtr& func, const ParameterValues& input_values)
    {
        const TypePtr& return_type = func->return_type();

        if (vector<Primitive> comptime_values; is_constexpr(func, input_values, comptime_values))
        {
            if (VarPtr basic_value = CONSTEXPR_FUNCS.at(func->name())(return_type, comptime_values))
            {
                // revert back to nodes if the compile-time value is NaN or Inf
                if (not is_finite(basic_value))
                    return nullptr;

                assert(basic_value->type()->equals(return_type));
                return basic_value;
            }
        }
        return nullptr;
    }

    VarPtr serialize_constexpr(const string& category, const TypePtr& type, const ArgumentValues& input_values)
    {
        if (vector<Primitive> comptime_values; is_constexpr(category, input_values, comptime_values))
        {
            if (VarPtr basic_value = CONSTEXPR_FUNCS.at(category)(type, comptime_values))
            {
                // revert back to nodes if the compile-time value is NaN or Inf
                if (not is_finite(basic_value))
                    return nullptr;

                if (not basic_value->type()->equals(type))
                    throw type_error("Comptime expression did not evaluate to a " + type->to_string() + ", but instead evaluated to a " + basic_value->type()->to_string() + ".");

                return basic_value;
            }
        }
        return nullptr;
    }
}
