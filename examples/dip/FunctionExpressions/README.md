# Functions in DIPL expressions

`main.cpp` registers ordinary value callbacks, then uses them in nested numerical
calls and a logical expression. Arguments use the existing `FunctionArguments`
interface; returned values retain their units. No MAT support is required.

Build and run:

```sh
cmake --build build --target ExampleDipFunctionExpressions
./build/bin/ExampleDipFunctionExpressions
```

Expected output:

```text
0.13 m
true
```

For native MAT functions, build with `ENABLE_MAT=ON` and explicitly enable the
`materials` collection:

```sh
./build/bin/snt dip parse --functions materials --input file examples/dip/FunctionExpressions/materials.dip --print
```

Future collections use the same registry. Numerical and logical solvers retain
their existing operators; arguments evaluate eagerly using the surrounding
solver. Value-function arguments in expressions are independent, unnamed value
nodes with their evaluated type, shape, and units. Node-producing functions stay
in import/table contexts.
