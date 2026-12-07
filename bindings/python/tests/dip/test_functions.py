import json

import numpy as np
import pytest
from scinumtools3.dip import DIP, Environment, ValueNode, ValueNodeData
from scinumtools3.puq import Quantity


def test_native_hdf5_functions_read_values_attributes_and_expressions(tmp_path, run_h5py):
    filename = tmp_path / "scientific data μ.nc"
    run_h5py(
        """
        with h5py.File(sys.argv[1], "w") as output:
            # NetCDF-4 stores its variables in the same HDF5 datasets we read here.
            output.attrs["_NCProperties"] = "version=2,netcdf=4.9.2,hdf5=1.14.6"
            output.create_dataset("time", data=np.array([0.0, 1.0])).make_scale("time")
            samples = output.create_dataset("samples", data=np.array([10, 20], dtype="i2"))
            samples.dims[0].attach_scale(output["time"])
            samples.attrs["scale_factor"] = 0.1
            samples.attrs["add_offset"] = 273.15
            samples.attrs["_FillValue"] = -999
            samples.attrs["units"] = "K"
            output.create_dataset("enabled", data=np.bool_(True))
            output.create_dataset("labels", data=np.array(["a,)", "café"], dtype=object), dtype=h5py.string_dtype())
        """,
        filename,
    )
    path = json.dumps(str(filename), ensure_ascii=False)
    parser = DIP()
    parser.load_functions("hdf5")
    parser.load_functions("hdf5")
    parser.add_string(
        f"file str = {path}\n"
        'samples int[2] = hdf5_dataset({?file}, "/samples")\n'
        'scaled float[2] = (hdf5_dataset({?file}, "/samples") * hdf5_attribute({?file}, "/samples@scale_factor"))\n'
        'labels str[2] = hdf5_dataset({?file}, "/labels")\n'
        'enabled bool = (hdf5_dataset({?file}, "/enabled") && hdf5_attribute({?file}, "/samples@units") == "K")\n'
    )
    env = parser.parse(record_dependency_graph=True)
    np.testing.assert_array_equal(env["samples"].to_numpy(), [10, 20])
    np.testing.assert_allclose(env["scaled"].to_numpy(), [1.0, 2.0])
    np.testing.assert_array_equal(env["labels"].to_numpy(), ["a,)", "café"])
    assert env["enabled"].value is True
    filename.rename(tmp_path / "closed.nc")


@pytest.mark.parametrize("dtype", ["i1", "i2", "i4", "i8", "u1", "u2", "u4", "u8", "f4", "f8"])
def test_native_hdf5_numeric_storage_types(tmp_path, dtype, run_h5py):
    filename = tmp_path / "types.h5"
    expected = np.array([1, 2], dtype=dtype)
    run_h5py(
        """
        with h5py.File(sys.argv[1], "w") as output:
            expected = np.array([1, 2], dtype=sys.argv[2])
            output.create_dataset("data", data=expected)
            output.attrs["data"] = expected
        """,
        filename,
        dtype,
    )
    path = json.dumps(str(filename))
    parser = DIP()
    parser.load_functions("hdf5")
    parser.add_string(
        f'data float[2] = hdf5_dataset({path}, "/data")\n'
        f'attr float[2] = hdf5_attribute({path}, "/@data")\n'
    )
    env = parser.parse()
    np.testing.assert_array_equal(env["data"].to_numpy(), expected)
    np.testing.assert_array_equal(env["attr"].to_numpy(), expected)


def test_native_mat_functions_are_explicitly_loaded():
    pytest.importorskip("scinumtools3.mat")
    parser = DIP()
    parser.load_functions("materials")
    parser.load_functions("materials")
    parser.add_string(
        'formula str = "H2O"\n'
        'mass float = mat_substance_component_mass({?formula}) u\n'
        'water mat_substance({?formula})\n'
    )
    env = parser.parse()
    assert env["mass"].value == pytest.approx(18.015286, abs=1e-5)
    assert env["water.electrons"].value == 10
    assert env["water.component_mass"].value == env["mass"].value


def test_optional_function_modules_are_absent_by_default():
    parser = DIP()
    parser.add_string('water mat_substance("H2O")\n')
    with pytest.raises(RuntimeError, match="Unknown"):
        parser.parse()
    with pytest.raises(ValueError, match="Unknown DIPL function module"):
        DIP().load_functions("missing")


def test_one_shot_load_selects_function_collections(tmp_path):
    pytest.importorskip("scinumtools3.mat")
    source = tmp_path / "material model μ.dip"
    source.write_text('water mat_substance("H2O")\n', encoding="utf-8")
    with pytest.raises(RuntimeError, match="Unknown"):
        DIP.load(source)
    env = DIP.load(source, functions=["materials"])
    assert env["water.protons"].value == 10


def test_function_arguments_are_value_nodes():
    retained = []

    def calculate(env, scale, factor, label, enabled):
        assert all(isinstance(arg, ValueNode) for arg in (scale, factor, label, enabled))
        assert scale.name == "scale"
        assert scale.metadata.description == "scale parameter"
        assert factor.value == 2
        assert label.value == 'comma, parenthesis ) and quote "'
        assert enabled.value is True
        retained.extend((scale, factor, label))
        return ValueNodeData(scale.value * factor.value)

    dip = DIP()
    dip.add_function_value("calculate", calculate)
    dip.add_string(
        'scale int = 10\n'
        '  ?descr "scale parameter"\n'
        'result int = calculate({?scale}, 2, "comma, parenthesis ) and quote \\\"", true)\n'
    )
    env = dip.parse()
    assert env["result"].value == 20
    # Python may keep either form of argument after the callback returns.
    del env, dip
    assert retained[0].value == 10
    assert retained[1].value == 2
    assert retained[2].value.endswith('"')


def test_function_reference_array_units_source_and_relative(tmp_path):
    remote = tmp_path / "remote.dipl"
    remote.write_text('data float[2,2] = [[1,2],[3,4]] cm\n')

    def echo(env, node):
        assert node.shape == [2, 2]
        assert node.units == Quantity("cm")
        return ValueNodeData(node.to_numpy(), "cm")

    dip = DIP()
    dip.add_source("remote", str(remote))
    dip.add_function_value("echo", echo)
    dip.add_string(
        'group\n'
        '  local float[2,2] = [[1,2],[3,4]] cm\n'
        '  relative float[2,2] = echo({.local}) m\n'
        '  external float[2,2] = echo({remote?data}) m\n'
    )
    env = dip.parse(record_dependency_graph=True)
    np.testing.assert_array_equal(env["group.relative"].to_numpy(), [[.01, .02], [.03, .04]])
    np.testing.assert_array_equal(env["group.external"].to_numpy(), [[.01, .02], [.03, .04]])


def test_node_function_arguments():
    def generated(env, count, label):
        return [ValueNode("count", count.value), ValueNode("label", label.value)]

    dip = DIP()
    dip.add_function_nodes("generated", generated)
    dip.add_string('group generated(3, "sample")\n')
    env = dip.parse()
    assert env["group.count"].value == 3
    assert env["group.label"].value == "sample"


@pytest.mark.parametrize("arguments", ["1,", "1,,2", "word", "1 + 2", "[1,2]", "nested()", "{?missing}"])
def test_invalid_function_arguments_do_not_invoke_callback(arguments):
    called = []

    def callback(env, *args):
        called.append(True)
        return ValueNodeData(1)

    dip = DIP()
    dip.add_function_value("callback", callback)
    dip.add_string(f"result int = callback({arguments})\n")
    with pytest.raises(RuntimeError):
        dip.parse()
    assert called == []


def test_function_callback_arity_errors_are_reported():
    dip = DIP()
    dip.add_function_value("legacy", lambda env: ValueNodeData(1))
    dip.add_string("value int = legacy(2)\n")
    with pytest.raises(TypeError):
        dip.parse()


def test_function_scalar_value():

    def jerk(env: Environment):
        return ValueNodeData(True)
    def snap(env: Environment):
        return ValueNodeData(1234, "kg")
    def crackle(env: Environment):
        return ValueNodeData(1.234e5, "mm")
    def pop(env: Environment):
        return ValueNodeData("pop")

    # prepare node collections
    dip = DIP()
    dip.add_function_value("jerk", jerk)
    dip.add_function_value("snap", snap)
    dip.add_function_value("crackle", crackle)
    dip.add_function_value("pop", pop)
    dip.add_string(
        "jerk bool = jerk()\n"
        "snap int = snap() g\n"
        "crackle float = crackle() m\n"
        "pop str = pop()"
    )
    env = dip.parse()
    assert env.nodes.size() == 4

    assert env.nodes[0].to_string() == "true"
    assert env['jerk'].value

    assert env.nodes[1].to_string() == "1234000 g"
    assert env['snap'].value == 1234000
    assert env['snap'].units == Quantity("g")

    assert env.nodes[2].to_string() == "123.4 m"
    assert env['crackle'].value == 123.4
    assert env['crackle'].units == Quantity("m")

    assert env.nodes[3].to_string() == "\"pop\""
    assert env['pop'].value == "pop"

def test_function_list_value():

    def jerk(env: Environment):
        return ValueNodeData([True,False,True])
    def snap(env: Environment):
        return ValueNodeData([1234,2345,3456], "kg")
    def crackle(env: Environment):
        return ValueNodeData([1.234e5,2.34e5,3.4e5], "mm")
    def pop(env: Environment):
        return ValueNodeData(["pop","op","p"])

    # prepare node collections
    dip = DIP()
    dip.add_function_value("jerk", jerk)
    dip.add_function_value("snap", snap)
    dip.add_function_value("crackle", crackle)
    dip.add_function_value("pop", pop)
    dip.add_string(
        "jerk bool[3] = jerk()\n"
        "snap int[3] = snap() g\n"
        "crackle float[3] = crackle() m\n"
        "pop str[3] = pop()"
    )
    env = dip.parse()
    assert env.nodes.size() == 4

    assert env.nodes[0].to_string() == "[true, false, true]"
    assert env['jerk'].value == [True, False, True]

    assert env.nodes[1].to_string() == "[1234000, 2345000, 3456000] g"
    assert env['snap'].value == [1234000, 2345000, 3456000]
    assert env['snap'].units == Quantity("g")

    assert env.nodes[2].to_string() == "[123.4, 234, 340] m"
    assert env['crackle'].value == [123.4, 234, 340]
    assert env['crackle'].units == Quantity("m")

    assert env.nodes[3].to_string() == '["pop", "op", "p"]'
    assert env['pop'].value == ["pop", "op", "p"]

def test_function_array_value():

    def jerk(env: Environment):
        return ValueNodeData(np.array([[True,False,True],[False,True,False]]))
    def snap(env: Environment):
        return ValueNodeData(np.array([[12,23,34],[45,56,67]]), "kg")
    def crackle(env: Environment):
        return ValueNodeData(np.array([[1.2e3,2.3e4,5.6e7],[6.7e8,7.8e9,8.9e10]]), "mm")
    def pop(env: Environment):
        return ValueNodeData(np.array([["pop","op","p"],["o","po","opo"]]))

    # prepare node collections
    dip = DIP()
    dip.add_function_value("jerk", jerk)
    dip.add_function_value("snap", snap)
    dip.add_function_value("crackle", crackle)
    dip.add_function_value("pop", pop)
    dip.add_string(
        "jerk bool[2,3] = jerk()\n"
        "snap int[2,3] = snap() g\n"
        "crackle float[2,3] = crackle() m\n"
        "pop str[2,3] = pop()"
    )
    env = dip.parse()
    assert env.nodes.size() == 4

    assert env.nodes[0].to_string() == "[[true, false, true], [false, true, false]]"
    np.testing.assert_array_equal(env['jerk'].to_numpy(), [[True, False, True], [False, True, False]])

    assert env.nodes[1].to_string() == "[[12000, 23000, 34000], [45000, 56000, 67000]] g"
    np.testing.assert_array_equal(env['snap'].to_numpy(), [[12000, 23000, 34000], [45000, 56000, 67000]])
    assert env['snap'].units == Quantity("g")

    assert env.nodes[2].to_string() == "[[1.2, 23, 5.6e4], [6.7e5, 7.8e6, 8.9e7]] m"
    np.testing.assert_array_equal(env['crackle'].to_numpy(), [[1.2, 23, 5.6e4], [6.7e5, 7.8e6, 8.9e7]])
    assert env['crackle'].units == Quantity("m")

    assert env.nodes[3].to_string() == '[["pop", "op", "p"], ["o", "po", "opo"]]'
    np.testing.assert_array_equal(env['pop'].to_numpy(), [["pop", "op", "p"], ["o", "po", "opo"]])

def test_function_nodes():

    def bar(env: Environment):
        return [
            ValueNode("jerk", False),
            ValueNode("snap", 1234, "m"),
            ValueNode("crackle", 1.23e4, "kg"),
            ValueNode("pop", "pop"),
        ]

    # prepare node collections
    dip = DIP()
    dip.add_function_nodes("bar", bar)
    dip.add_string(
        "foo bar()"
    )
    env = dip.parse()
    assert env.nodes.size() == 4

    assert env.nodes[0].to_string() == "false"
    assert not env['foo.jerk'].value

    assert env.nodes[1].to_string() == "1234 m"
    assert env['foo.snap'].value == 1234
    assert env['foo.snap'].units == Quantity("m")

    assert env.nodes[2].to_string() == "1.23e4 kg"
    assert env['foo.crackle'].value == 1.23e4
    assert env['foo.crackle'].units == Quantity("kg")

    assert env.nodes[3].to_string() == "\"pop\""
    assert env['foo.pop'].value == "pop"
