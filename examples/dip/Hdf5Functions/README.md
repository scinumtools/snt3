# Reading HDF5 values from DIPL

The `hdf5` function collection uses the existing native HDF5 dependency. It
requires the `snt-dip-hdf5` adapter and explicit loading. MAT is not required.

From this directory, prepare a small input file. This fixture-generation snippet
uses Python with h5py; the native collection itself has no Python dependency.

```python
import h5py

with h5py.File("sample.h5", "w") as output:
    dataset = output.create_dataset("scale", data=2.5)
    dataset.attrs["valid"] = 1
    output.attrs["title"] = "Example scientific data"
```

Then run the CLI built in the repository:

```sh
../../../build/bin/snt dip parse --functions hdf5 --input file parameters.dip --print
```

Expected values include `scale = 2.5`, `scaled = 6`, and `valid = true`.
File paths resolve against the process working directory. Both direct values
and expressions use the same function registry; C++ and Python select it with
`parser.load_functions("hdf5")` before parsing.

`hdf5_dataset(file, "/path")` reads a dataset.
`hdf5_attribute(file, "/path@name")` reads an attribute, including root
attributes through `/@name`. Escape literal `@` characters as `@@` in attribute
selectors. Supported arrays retain their shape and must match the DIPL node's
declared dimensions. Reads are raw and unitless. NetCDF-4 variables use the
same calls, without automatic scale/offset, fill-value, dimension, or unit
interpretation.
