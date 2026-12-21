//
// Created by jaket on 20/12/2026.
//

#include "ShadingLanguageXError_bindings.h"

#include <pybind11/gil_safe_call_once.h>

#include "error_handling/errors/AggregateError.h"

namespace
{
    optional<string> get_file(const ShadingLanguageXError& error)
    {
        if (const SharedPathPtr& path = error.debug_info().path())
            return path->string();
        return std::nullopt;
    }

    optional<size_t> get_line(const ShadingLanguageXError& error)
    {
        if (const size_t line = error.debug_info().line(); line > 0)
            return line;
        return std::nullopt;
    }

    vector<ShadingLanguageXError> get_errors(const ShadingLanguageXError& error)
    {
        if (const auto* aggregate = dynamic_cast<const AggregateError*>(&error))
            return aggregate->errors();
        return {error};
    }

    py::object create_exception(const py::handle& type, const ShadingLanguageXError& error)
    {
        py::object exception = type(error.what());
        exception.attr("category") = error.category();
        exception.attr("message") = error.message();
        exception.attr("file") = get_file(error);
        exception.attr("line") = get_line(error);
        exception.attr("errors") = get_errors(error);
        return exception;
    }
}

void bind_shading_language_x_error(py::module_& m)
{
    py::class_<ShadingLanguageXError>(m, "ErrorInfo")
        .def_property_readonly("category", &ShadingLanguageXError::category)
        .def_property_readonly("message", &ShadingLanguageXError::message)
        .def_property_readonly("file", &get_file)
        .def_property_readonly("line", &get_line)
        .def("__str__", &ShadingLanguageXError::what);

    PYBIND11_CONSTINIT static py::gil_safe_call_once_and_store<py::object> exception_type;
    exception_type.call_once_and_store_result([&] {
        return py::exception<ShadingLanguageXError>(m, "ShadingLanguageXError", PyExc_RuntimeError);
    });

    py::register_exception_translator([](std::exception_ptr ptr) {
        try
        {
            if (ptr)
                std::rethrow_exception(ptr);
        }
        catch (const ShadingLanguageXError& error)
        {
            const py::object& type = exception_type.get_stored();
            py::set_error(type, create_exception(type, error));
        }
    });
}
