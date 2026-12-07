# Named function calls

This example registers one generic `OperatorFunction<Atom>`. Its evaluator
looks up the captured function name in an application-owned map, then passes
the evaluated arguments to that function in source order. EXS does not depend
on DIPL or on a particular function registry.

The expression `sum(twice(3), sum(1, 2, 3), answer())` evaluates to `54`.
It includes nested calls, a variable argument count, and a zero-argument call.
The composition graph retains `sum`, `twice`, and `answer` separately even
though all calls use the same operator implementation.

Build and run from the repository root:

```sh
cmake --build build --target ExampleSolverFunctions
ctest --test-dir build -R '^example.exs.functions$' --output-on-failure
```

The example uses the standard numeric/Boolean atom. Other atom types can
represent strings, arrays, units, or application data. Argument evaluation is
eager; arity, accepted types, and unknown-function errors are controlled by
the application evaluator.
