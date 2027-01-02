//
// Created by mxslc contributors
//

#include "TypeInfo_bindings.h"

#include <pybind11/operators.h>

#include "reflection/TypeInfo.h"

using namespace mxslc::reflection;

void bind_type_info(py::module_& m)
{
    py::class_<TypeInfo>(m, "TypeInfo")
        .def_readonly("name", &TypeInfo::name)
        .def_readonly("scope", &TypeInfo::scope)
        .def(py::self == py::self)
        .def(py::self != py::self)
        .def("__repr__", [](const TypeInfo& type)
        {
            return "TypeInfo(name='" + type.name + "', scope='" + type.scope + "')";
        });
}
