import mxslc
import pytest


def test_errors_are_runtime_errors():
    with pytest.raises(RuntimeError, match="-- Syntax error"):
        mxslc.compile_string_to_string("float x = ;")


def test_error_in_a_string_has_a_category_message_and_line():
    with pytest.raises(mxslc.ShadingLanguageXError) as info:
        mxslc.compile_string_to_string("float x = 1.0;\nfloat y = nope;\n")

    error = info.value
    assert error.category == "Runtime error"
    assert error.message == "Variable or parameterless function not defined: nope."
    assert error.file is None
    assert error.line == 2
    assert [(e.category, e.message, e.file, e.line) for e in error.errors] == [
        ("Runtime error", "Variable or parameterless function not defined: nope.", None, 2)
    ]
    assert str(error.errors[0]) == str(error)


def test_error_in_a_file_or_source_has_its_path(tmp_path):
    path = tmp_path / "bad.mxsl"
    path.write_text("float x = 1.0;\nfloat y = nope;\n")
    with pytest.raises(mxslc.ShadingLanguageXError) as info:
        mxslc.compile_file_to_string(path)
    assert (info.value.file, info.value.line) == (str(path), 2)

    opts = mxslc.CompileOptions(sources={"sub/lib.mxsl": "\nfloat b = nope;\n"})
    with pytest.raises(mxslc.ShadingLanguageXError) as info:
        mxslc.compile_string_to_string('#include "sub/lib.mxsl"\n', opts)
    assert (info.value.file, info.value.line) == ("sub/lib.mxsl", 2)


def test_every_error_is_listed():
    with pytest.raises(mxslc.ShadingLanguageXError) as info:
        mxslc.compile_string_to_string("float x = ;\nfloat y = 1.0;\nfloat z = ;\n")

    assert info.value.category == ""
    assert info.value.line is None
    assert [(e.category, e.line) for e in info.value.errors] == [("Syntax error", 1), ("Syntax error", 3)]
