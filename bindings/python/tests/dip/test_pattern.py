from scinumtools3.dip import DIP, pattern


def test_native_extractor_round_trips_source_and_values(tmp_path, run_h5py):
    path = tmp_path / "measurement μ Δοκιμή.h5"
    run_h5py(
        """
        with h5py.File(sys.argv[1], "w") as f:
            f.create_dataset("signal", data=np.array([1.25, 2.5], dtype="f8"))
        """,
        path,
    )
    command = pattern.Extractor(path)
    assert set(command.formats()) == {"hdf5", "netcdf4"}
    assert command.execute().root.datasets[0].values is None
    options = pattern.Options()
    options.include_dataset_values = True
    command.argument_options(options)
    result = command.execute()
    del command
    assert result.format == "hdf5"
    assert result.source.samefile(path)
    assert result.root.datasets[0].values == [1.25, 2.5]
    assert "signal float64[2] = [1.25, 2.5]" in result.to_dipl()
    parser = DIP()
    parser.add_string(result.to_dipl())
    parser.parse()


def test_custom_reader_uses_native_pattern_model(tmp_path):
    class Example(pattern.Reader):
        def format(self): return "example"
        def accepts(self, path): return True
        def extract(self, path, options):
            result = pattern.Pattern()
            value = pattern.Dataset()
            value.name, value.dtype, value.values = "signal", "float64", [1.2345678901234567]
            root = pattern.Group()
            root.datasets = [value]
            result.root = root
            return result
    path = tmp_path / "example.txt"
    path.write_text("example", encoding="utf-8")
    command = pattern.Extractor(path)
    command.argument_reader(Example())
    command.argument_format("example")
    assert "signal float64 = 1.2345678901234567" in command.execute().to_dipl()


def test_checker_and_comparison_return_owned_results(tmp_path, run_h5py):
    path = tmp_path / "file μ.h5"
    run_h5py(
        """
        with h5py.File(sys.argv[1], "w") as f:
            f.create_dataset("signal", data=[1, 2])
        """,
        path,
    )
    extracted = pattern.Extractor(path).execute()
    expected = pattern.Pattern.from_dipl(extracted.to_dipl())
    assert pattern.compare(expected, extracted).matches()
    saved = tmp_path / "contract Δοκιμή.dip"
    saved.write_text(expected.to_dipl(), encoding="utf-8")
    command = pattern.Checker(path, saved)
    assert command.execute().matches()
    run_h5py(
        """
        with h5py.File(sys.argv[1], "r+") as f:
            f.create_dataset("extra", data=1)
        """,
        path,
    )
    result = command.execute()
    del command
    assert not result.matches()
    assert result.differences[0].path == "extra"


def test_compound_layout_is_inspectable_and_editable(tmp_path, run_h5py):
    path = tmp_path / "compound μ.h5"
    run_h5py(
        """
        with h5py.File(sys.argv[1], "w") as f:
            f.create_dataset("records", shape=(5, 18), dtype=np.dtype([("gain", "i2"), ("signal", "f4")]))
            f.create_dataset("ragged", shape=(2,), dtype=h5py.vlen_dtype(np.dtype("f4")))
        """,
        path,
    )
    actual = pattern.Extractor(path).execute()
    expected = pattern.Pattern.from_dipl(actual.to_dipl())
    records = next(item for item in expected.root.datasets if item.name == "records")
    assert records.shape == [5, 18] and records.dtype == "compound"
    assert isinstance(records.layout, pattern.Datatype)
    assert {(item.name, item.kind) for item in records.layout.members} == {("gain", "int16"), ("signal", "float32")}
    ragged = next(item for item in expected.root.datasets if item.name == "ragged")
    assert ragged.layout.kind == "vlen" and ragged.layout.element.kind == "float32"
    source = expected.to_dipl().replace("gain int16 = none", "gain int32 = none")
    report = pattern.compare(pattern.Pattern.from_dipl(source), actual)
    assert not report.matches() and report.differences[0].path == "records.__members.gain"
    ragged.layout.element.kind = "float64"
    assert not pattern.compare(expected, actual).matches()


def test_compound_dataset_payload_is_inspectable(tmp_path, run_h5py):
    path = tmp_path / "compound payload μ.h5"
    run_h5py(
        """
        with h5py.File(sys.argv[1], "w") as f:
            record = np.dtype([("gain", "i2"), ("weights", "f4", (2, 3))])
            data = np.zeros(2, dtype=record)
            data["gain"] = [3, 4]
            data["weights"] = [[[1, 2, 3], [4, 5, 6]], [[7, 8, 9], [10, 11, 12]]]
            f.create_dataset("table", data=data)
        """,
        path,
    )
    options = pattern.Options()
    options.include_dataset_values = True
    command = pattern.Extractor(path)
    command.argument_options(options)
    actual = command.execute()
    table = actual.root.datasets[0]
    assert table.complex_values == [
        {"gain": 3, "weights": [[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]]},
        {"gain": 4, "weights": [[7.0, 8.0, 9.0], [10.0, 11.0, 12.0]]},
    ]
    expected = pattern.Pattern.from_dipl(actual.to_dipl())
    assert expected.root.datasets[0].complex_values == table.complex_values
    assert pattern.compare(expected, actual).matches()
