//
// Created by mxslc contributors
//

#include "FunctionInfo_bindings.h"

#include <pybind11/operators.h>

#include "reflection/FunctionInfo.h"

using namespace mxslc::reflection;

void bind_function_info(py::module_& m)
{
    py::class_<FunctionInfo>(m, "FunctionInfo")
        .def_readonly("name", &FunctionInfo::name)
        .def_readonly("scope", &FunctionInfo::scope)
        .def(py::self == py::self)
        .def(py::self != py::self)
        .def("__repr__", [](const FunctionInfo& func)
        {
            return "FunctionInfo(name='" + func.name + "', scope='" + func.scope + "')";
        });
}
