import mxslc


def test_get_keywords():
    keywords = mxslc.get_keywords()

    assert keywords == sorted(keywords)
    assert {"if", "node", "and", "xor"} <= set(keywords)
    assert "true" not in keywords


def test_reflect_types():
    types = mxslc.reflect().types
    pairs = [(t.name, t.scope) for t in types]

    assert pairs == sorted(set(pairs))
    assert {
        ("vector3", "mtlx_stdlib"),
        ("vec3", "mxsl_stdlib"),
        ("BSDF", "mtlx_stdlib"),
        ("void", "mxsl_stdlib"),
        ("auto", "mxsl_stdlib"),
        ("T", "mxsl_stdlib"),
    } <= set(pairs)
    assert "float3" not in {t.name for t in types}


def test_reflect_functions():
    functions = mxslc.reflect().functions
    pairs = [(f.name, f.scope) for f in functions]

    assert pairs == sorted(set(pairs))
    assert {
        ("add", "mtlx_stdlib"),
        ("standard_surface", "mtlx_stdlib"),
        ("combine", "mxsl_stdlib"),
    } <= set(pairs)
    assert not {"and", "out", "__add__", "sinh"} & {f.name for f in functions}


def test_reflect_with_version():
    opts = mxslc.CompileOptions(version = "1.38.10")

    assert "hextiledimage" not in {f.name for f in mxslc.reflect(opts).functions}
    assert ("hextiledimage", "mtlx_stdlib") in {(f.name, f.scope) for f in mxslc.reflect().functions}


def test_reflect_user_types_and_functions():
    source = (
        "class Light\n{\n    vec3 pos;\n}\n\n"
        "using Ray = {vec3 origin, vec3 dir};\n"
        "using vector3 = float;\n\n"
        "float add(float a, float b)\n{\n    return a - b;\n}\n\n"
        "float brighten(float x)\n{\n    return x * 2.0;\n}\n\n"
        "float brighten(float x, float scale)\n{\n    return x * scale;\n}\n"
    )
    reflection = mxslc.reflect_from_string(source)
    type_pairs = [(t.name, t.scope) for t in reflection.types]
    func_pairs = [(f.name, f.scope) for f in reflection.functions]

    assert type_pairs == sorted(set(type_pairs))
    assert func_pairs == sorted(set(func_pairs))
    assert {("Light", "global"), ("Ray", "global"), ("vector3", "global"), ("vector3", "mtlx_stdlib")} <= set(type_pairs)
    assert {("brighten", "global"), ("add", "global"), ("add", "mtlx_stdlib")} <= set(func_pairs)


def test_reflect_user_names_from_file(tmp_path):
    (tmp_path / "light.mxsl").write_text("class Light\n{\n    vec3 pos;\n}\n")
    reflection = mxslc.reflect_from_file(tmp_path / "light.mxsl")

    assert ("Light", "global") in {(t.name, t.scope) for t in reflection.types}
