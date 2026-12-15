"""The shared pattern format, exercised through the CLI and Python binding."""
import json

import pytest


@pytest.fixture
def scientific_files(tmp_path):
    h5py = pytest.importorskip("h5py")
    import numpy as np
    root = tmp_path / "patterns μ Δοκιμή"
    root.mkdir()
    hdf5 = root / "instrument café.h5"
    with h5py.File(hdf5, "w") as f:
        observations = f.create_group("observations")
        temperature = observations.create_dataset("temperature", data=np.array([[1, 2], [3, 4]], dtype=">f4"))
        temperature.attrs["units"] = "K"
        f.create_dataset("empty", shape=(0, 3), dtype="u2")
        f.create_dataset("enabled", data=np.array(True))
        f.create_dataset("extremes", data=np.array([0, 2**64 - 1], dtype="u8"))
        f.create_dataset("special", data=np.array([-0.0, np.nan, np.inf, -np.inf]))
        f.create_dataset("escaped names.Δοκιμή", data=np.array([b"quote\"", b"slash\\", b"line\n"]))
        f.create_dataset("text", data=np.array(["α", "Δοκιμή"], dtype=h5py.string_dtype()))
    netcdf = root / "observations.nc"
    with h5py.File(netcdf, "w") as f:
        f.attrs["_NCProperties"] = "version=2,netcdf=4,hdf5=1"
        time = f.create_dataset("time", data=np.array([0, 1, 2], dtype="f8"), maxshape=(None,))
        time.make_scale("time")
        time.attrs["_Netcdf4Dimid"] = np.int32(0)
        time.attrs["units"] = "s"
        x = f.create_dataset("x", data=np.zeros(2, dtype="f4"))
        x.make_scale("This is a netCDF dimension but not a netCDF variable.         2")
        x.attrs["_Netcdf4Dimid"] = np.int32(1)
        data = f.create_dataset("temperature", data=np.arange(6, dtype="f4").reshape(3, 2))
        data.dims[0].attach_scale(time)
        data.dims[1].attach_scale(x)
        data.attrs["quality"] = np.array([7], dtype="i4")
    return hdf5, netcdf


def test_pattern_help_and_formats(cli):
    assert b"pattern" in cli("dip", "--help").stdout
    for args in [("dip", "pattern"), ("dip", "pattern", "extract", "--help")]:
        result = cli(*args)
        assert result.returncode == 0
        assert b"__attrs" in result.stdout and b"netcdf4" in result.stdout
    assert cli("dip", "pattern", "formats").stdout.split() == [b"netcdf4", b"hdf5"]
    for args in [("extract",), ("extract", "input", "--max-values", "-1"),
                 ("extract", "input", "--max-bytes"), ("extract", "input", "--unknown")]:
        assert cli("dip", "pattern", *args).returncode == 2


def test_compound_and_vlen_patterns_check_member_types(cli, tmp_path):
    h5py = pytest.importorskip("h5py")
    import numpy as np
    path = tmp_path / "compound μ café.h5"
    record = np.dtype([("gain", "i2"), ("weights", "f4", (2, 3))])
    with h5py.File(path, "w") as f:
        data = f.create_dataset("table", shape=(5, 18), dtype=record)
        data.attrs["_FillValue"] = np.zeros((), dtype=record)
        f.create_dataset("ragged", shape=(4,), dtype=h5py.vlen_dtype(np.dtype("f4")))
    contract = tmp_path / "pattern Δοκιμή.dip"
    extracted = cli("dip", "pattern", "extract", path, "--output", contract)
    assert extracted.returncode == 0, extracted.stderr
    source = contract.read_text(encoding="utf-8")
    assert 'schema_version uint64 = 3' in source
    assert 'complex_values str = "payload"' in source
    assert source.count("$schema ") == 1  # Dataset and fill attribute reuse the same record schema.
    assert "__shape uint64[2] = [5, 18]" in source
    assert "__array_shape uint64[2] = [2, 3]" in source
    assert "__values list[1]" in source
    assert cli("dip", "validate", contract).returncode == 0
    checked = cli("dip", "pattern", "check", path, "--pattern", contract, "--json")
    assert checked.returncode == 0, checked.stderr
    assert json.loads(checked.stdout)["matches"]
    contract.write_text(
        source.replace("gain int16 = none", "gain int32 = none").replace("gain int16 = 0", "gain int32 = 0"),
        encoding="utf-8",
    )
    changed = cli("dip", "pattern", "check", path, "--pattern", contract, "--json")
    assert changed.returncode == 1, changed.stderr
    paths = {item["path"] for item in json.loads(changed.stdout)["differences"]}
    assert paths == {"table.__members.gain", "table.__attrs._FillValue.__members.gain"}
    payload = cli("dip", "pattern", "extract", path, "--include-values")
    assert payload.returncode == 2 and b"Variable-length datatype payload extraction is not supported" in payload.stderr


def test_compound_dataset_payload_round_trips(cli, tmp_path):
    h5py = pytest.importorskip("h5py")
    import numpy as np
    path = tmp_path / "compound payload café.h5"
    record = np.dtype([("gain", "i2"), ("weights", "f4", (2, 3))])
    data = np.zeros(2, dtype=record)
    data["gain"] = [3, 4]
    data["weights"] = [[[1, 2, 3], [4, 5, 6]], [[7, 8, 9], [10, 11, 12]]]
    with h5py.File(path, "w") as f:
        f.create_dataset("table", data=data)
    contract = tmp_path / "compound payload.dip"
    extracted = cli("dip", "pattern", "extract", path, "--include-values", "--output", contract)
    assert extracted.returncode == 0, extracted.stderr
    source = contract.read_text(encoding="utf-8")
    assert 'schema_version uint64 = 3' in source
    assert 'complex_values str = "payload"' in source
    assert "__values list[2]" in source
    assert "gain int16 = 3" in source
    assert "weights float32[2,3] = [[1, 2, 3], [4, 5, 6]]" in source
    assert cli("dip", "validate", contract).returncode == 0
    checked = cli("dip", "pattern", "check", path, "--pattern", contract, "--json")
    assert checked.returncode == 0, checked.stderr
    assert json.loads(checked.stdout)["matches"]


def test_extract_exact_hdf5_pattern_and_binary_output(cli, scientific_files, tmp_path):
    hdf5, _ = scientific_files
    result = cli("dip", "pattern", "extract", hdf5)
    assert result.returncode == 0, result.stderr
    assert b'format str = "hdf5"' in result.stdout
    assert b"observations.temperature float32[2,2] = none" in result.stdout
    assert b"empty uint16[0,3] = none" in result.stdout
    assert b"enabled bool = none" in result.stdout
    assert b'__attrs\n    units str = "K"' in result.stdout
    assert b"\r\n" not in result.stdout
    output = tmp_path / "pattern δοκιμή.dip"
    saved = cli("dip", "pattern", "extract", hdf5, "--output", output)
    assert saved.returncode == 0, saved.stderr
    assert output.read_bytes() == result.stdout
    assert cli("dip", "validate", output).returncode == 0
    collision = cli("dip", "pattern", "extract", hdf5, "--output", output)
    assert collision.returncode == 2 and b"already exists" in collision.stderr
    assert output.read_bytes() == result.stdout
    with_values = cli("dip", "pattern", "extract", hdf5, "--include-values")
    assert with_values.returncode == 0, with_values.stderr
    assert b"[[1, 2], [3, 4]]" in with_values.stdout
    assert b"18446744073709551615" in with_values.stdout
    assert b"special float64[4] = [-0, NaN, inf, -inf]" in with_values.stdout
    output.unlink()
    output.write_bytes(with_values.stdout)
    assert cli("dip", "validate", output).returncode == 0
    relative = cli("dip", "pattern", "extract", hdf5.name, cwd=hdf5.parent)
    assert relative.stdout == result.stdout


def test_netcdf4_semantics_and_switches(cli, scientific_files, tmp_path):
    _, netcdf = scientific_files
    result = cli("dip", "pattern", "extract", netcdf)
    assert result.returncode == 0, result.stderr
    assert b'format str = "netcdf4"' in result.stdout
    assert b"time uint64 = 3" in result.stdout
    assert b"x uint64 = 2" in result.stdout
    assert b"quality int32 = 7" in result.stdout
    assert b"0 link = {?__dims.time}" in result.stdout
    assert b"1 link = {?__dims.x}" in result.stdout
    assert b"x float32" not in result.stdout
    for hidden in [b"DIMENSION_LIST", b"REFERENCE_LIST", b"_NCProperties", b"_Netcdf4", b"DIMENSION_SCALE"]:
        assert hidden not in result.stdout
    assert b"unlimited bool" not in result.stdout
    grown = cli("dip", "pattern", "extract", netcdf, "--unlimited-dimensions")
    assert grown.returncode == 0 and b"unlimited bool = true" in grown.stdout
    plain = cli("dip", "pattern", "extract", netcdf, "--format", "netcdf", "--no-dimensions", "--no-attributes")
    assert plain.returncode == 0, plain.stderr
    assert b"__dims\n" not in plain.stdout and b"__attrs\n" not in plain.stdout
    output = tmp_path / "netcdf.dip"
    output.write_bytes(result.stdout)
    assert cli("dip", "validate", output).returncode == 0


def test_limits_do_not_publish_partial_pattern(cli, scientific_files, tmp_path):
    hdf5, _ = scientific_files
    output = tmp_path / "failed.dip"
    result = cli("dip", "pattern", "extract", hdf5, "--include-values", "--max-values", "1", "--output", output)
    assert result.returncode == 2 and b"limit" in result.stderr
    assert result.stdout == b"" and not output.exists()


def test_classic_netcdf_is_rejected(cli, tmp_path):
    path = tmp_path / "classic.nc"
    path.write_bytes(b"CDF\x01" + b"\0" * 32)
    result = cli("dip", "pattern", "extract", path)
    assert result.returncode == 2 and b"Classic NetCDF is not supported" in result.stderr


def test_plain_hdf5_is_not_relabelled_as_netcdf(cli, tmp_path):
    h5py = pytest.importorskip("h5py")
    path = tmp_path / "plain café.nc"
    with h5py.File(path, "w") as f:
        f.create_dataset("scalar", data=1)
    assert b'format str = "hdf5"' in cli("dip", "pattern", "extract", path).stdout
    for format_name in ("netcdf", "netcdf4"):
        result = cli("dip", "pattern", "extract", path, "--format", format_name)
        assert result.returncode == 2 and b"does not match" in result.stderr


@pytest.mark.parametrize("format_name,enabled", [("hdf5", True), ("hdf5", False), ("netcdf4", False)])
def test_check_rejects_inapplicable_dimensions(cli, scientific_files, tmp_path, format_name, enabled):
    _, netcdf = scientific_files
    extracted = cli("dip", "pattern", "extract", netcdf)
    assert extracted.returncode == 0, extracted.stderr
    source = extracted.stdout.decode("utf-8").replace('format str = "netcdf4"', f'format str = "{format_name}"')
    if not enabled:
        source = source.replace("include_dimensions bool = true", "include_dimensions bool = false")
    contract = tmp_path / "invalid dimensions.dip"
    contract.write_text(source, encoding="utf-8")
    result = cli("dip", "pattern", "check", netcdf, "--pattern", contract)
    assert result.returncode == 2 and b"__dims" in result.stderr


def test_check_matches_reports_changes_and_obeys_flags(cli, scientific_files, tmp_path):
    hdf5, _ = scientific_files
    output = tmp_path / "contract Δοκιμή.dip"
    extracted = cli("dip", "pattern", "extract", hdf5, "--include-values")
    assert extracted.returncode == 0, extracted.stderr
    output.write_bytes(extracted.stdout)
    result = cli("dip", "pattern", "check", hdf5, "--pattern", output, "--json")
    assert result.returncode == 0, result.stderr
    assert json.loads(result.stdout) == {"matches": True, "truncated": False, "differences": []}
    h5py = pytest.importorskip("h5py")
    with h5py.File(hdf5, "r+") as f:
        f["observations/temperature"][0,0] = 9
        f.create_dataset("extra", data=1)
    result = cli("dip", "pattern", "check", hdf5, "--pattern", output, "--json")
    assert result.returncode == 1, result.stderr
    report = json.loads(result.stdout)
    assert not report["matches"]
    assert any(d["path"] == "observations.temperature" and d["category"] == "value" for d in report["differences"])
    assert any(d["path"] == "extra" and d["category"] == "extra" for d in report["differences"])
    limited = cli("dip", "pattern", "check", hdf5, "--pattern", output, "--json", "--max-differences", "1")
    assert limited.returncode == 1 and json.loads(limited.stdout)["truncated"]
    text = output.read_text(encoding="utf-8").replace("observations.temperature float32[2,2] = [[1, 2], [3, 4]]",
        'observations.temperature float32[2,2] = [[1, 2], [3, 4]]\n  !tags ["ignore-value"]')
    output.write_text(text + '\n__flags\n  allow-extra bool = true\n', encoding="utf-8")
    assert cli("dip", "pattern", "check", hdf5, "--pattern", output).returncode == 0
    output.write_text(text + '\n__flags\n  optional bool = true\n', encoding="utf-8")
    assert cli("dip", "pattern", "check", hdf5, "--pattern", output).returncode == 2


def test_check_netcdf_and_invalid_inputs(cli, scientific_files, tmp_path):
    _, netcdf = scientific_files
    output = tmp_path / "netcdf-pattern.dip"
    output.write_bytes(cli("dip", "pattern", "extract", netcdf).stdout)
    result = cli("dip", "pattern", "check", netcdf, "--pattern", output)
    assert result.returncode == 0, result.stderr
    assert cli("dip", "pattern", "check", netcdf).returncode == 2
    assert cli("dip", "pattern", "check", netcdf, "--pattern", output, "--include-values").returncode == 2
    output.write_text("value int32 = 1\n", encoding="utf-8")
    assert cli("dip", "pattern", "check", netcdf, "--pattern", output).returncode == 2


def test_legacy_cf_netcdf_without_identification_or_dimension_ids(cli, tmp_path):
    h5py = pytest.importorskip("h5py")
    import numpy as np
    path = tmp_path / "legacy CF café.nc"
    with h5py.File(path, "w") as f:
        f.attrs["Conventions"] = np.bytes_("CF-1.6")
        group = f.create_group("observations")
        time = group.create_dataset("time", data=np.array([0,1], dtype="f8"))
        time.make_scale("time")
        signal = group.create_dataset("signal", data=np.array([1,2], dtype="f4"))
        signal.dims[0].attach_scale(time)
        signal.attrs["description"] = h5py.Empty("S1")
    output = tmp_path / "legacy.dip"
    result = cli("dip", "pattern", "extract", path, "--output", output)
    assert result.returncode == 0, result.stderr
    source = output.read_text(encoding="utf-8")
    assert 'format str = "netcdf4"' in source
    assert 'description str = ""' in source
    assert "REFERENCE_LIST" not in source
    assert cli("dip", "pattern", "check", path, "--pattern", output).returncode == 0
