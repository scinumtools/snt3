# Functions

DIPL allows functions provided by the host implementation to be invoked from within a DIPL document.
Functions extend the built-in expression syntax with custom logic and allow parameter values or nodes to be generated dynamically.

**Note:** The input and output data of a user-defined function may differ depending on the host implementation and the particular use case. However, the function interface defined by DIPL remains consistent: the environment list is passed to the function in the defined form, and the function returns a value/node list in the defined form.

## Function Calls

A function call consists of a function name followed by parentheses:

```DIPL 
# standard node definition
side float = 5 cm

# value injection from functions
volume float = fn_volume() cm3
surface int = fn_surface() mm2
prime bool = is_prime()
value str = print_value()

# node import from functions
parameters fetch_params()
shape
  shape_settings()
```

The function name identifies a function provided by the interpreter implementation. Implementations may provide functions written in the host language, such as C++, Python, or another supported language.

## Function Arguments

Every function invocation receives an implicit `data` argument containing a copy of the value nodes that have already been parsed at the point of invocation.

In the reference implementation, this argument is represented by a `dip::Environment` object.

Explicit positional arguments may additionally be supplied in the function
call. Each argument MUST be either a reference to one value node or a direct
string, number, or boolean literal. Arguments MUST be resolved before the
function is invoked and supplied in source order together with the implicit
`data` argument.

```DIPL 
scale float = 10 cm
result float = calculate({?scale}, 2)
```

A reference supplies an independent snapshot of the value node, preserving
its type, value, shape, units, and metadata. Absolute, source-qualified, and
relative value references use the normal reference resolution rules. The
referenced value MUST already be available at the invocation point. Array
values and explicitly typed `none` values can be passed by reference.
Reference reads participate in dependency recording. A sliced reference
supplies the selected value with its resulting shape.

A direct literal is converted into an unnamed temporary value node using the
normal literal parser. The reference implementation infers `str`, `bool`,
`int64`, or `float64`; numeric literals may include units, for example
`calculate(3 cm, 2)`. Literal and referenced arguments therefore have the same
callback representation. Changes to an argument snapshot MUST NOT change the
referenced node.

Arguments can be separated by whitespace and line breaks around commas.
Empty argument lists remain valid. Missing arguments and trailing commas are
invalid. Bare names, raw source references, subtree references, array
literals, untyped `none`, argument expressions, and nested function calls are
not supported as explicit arguments. Use a typed value-node reference when a
value needs its own array shape or prior evaluation.

The host function is responsible for checking the number and types of its
arguments. Incompatible arguments MUST cause evaluation to fail.

### Calls inside expressions in the reference implementation

The SNT reference implementation also accepts registered **value functions**
inside parenthesized numerical and logical expressions. Their arguments may
contain nested value-function calls and operations supported by the surrounding
expression solver:

```DIPL
# With the optional materials collection enabled by the host:
protons float = (2 * mat_element_protons("Fe") + 1)
iron bool = (mat_element_protons(mat_element_expression("Fe")) == 26)
mass float = (2 * mat_substance_component_mass("H2O")) kg
```

This uses the same registry as direct calls, including application callbacks.
Arguments evaluate eagerly in source order and arrive as independent, unnamed
value nodes preserving their evaluated types, shapes, and units. These
expression snapshots do not retain declaration paths or descriptive metadata.
Direct calls retain the reference-snapshot behavior described above. Undefined
expression arguments and undefined function results are rejected. Node-producing
functions cannot be used as expression operands. String arguments use double
quotes, with commas and parentheses inside strings preserved for literal parsing.
Existing built-in operators take precedence over registered function names.

Numerical and logical expressions retain their existing sets of operators.
For example, the logical solver can compare numerical function results, but
does not acquire arithmetic operators through function registration. To use a
numerical calculation in a logical call, calculate it in a numerical node first
and pass a reference. Direct calls outside expression wrappers continue to use
the restricted literal/reference argument syntax above.

### Reference implementation callbacks

C++ functions may accept `(const dip::Environment&, const
dip::FunctionArguments&)`. `FunctionArguments` is the standard
`dip::ValueNode::ListType`, containing shared pointers to independent value
nodes. Existing callbacks taking only the environment remain supported for
calls without explicit arguments.

```cpp
parser.add_function_value("echo", [](const dip::Environment&,
                                      const dip::FunctionArguments& args) -> dip::ValueNodeData {
    if (args.size() != 1)
        throw std::invalid_argument("echo requires one argument");
    return {args[0]->value ? args[0]->value->clone() : nullptr, args[0]->units};
});
```

Python callbacks receive the environment followed by positional `ValueNode`
objects. Existing environment-only callbacks continue to work for `name()`.

```python
def calculate(data, scale, factor):
    return ValueNodeData(scale.value * factor.value, "cm")

parser.add_function_value("calculate", calculate)
```

The examples assume the usual C++ DIP includes (and `<stdexcept>`) or Python
imports of `DIP` and `ValueNodeData` from `scinumtools3.dip`.

## Function Collections

The SNT reference implementation groups related native functions into named
collections. These collections extend the reference implementation and are not
requirements for other DIPL implementations. Available collections are:

| Collection | Purpose | Availability |
|------------|---------|--------------|
| [`materials`](#materials-collection) | Material composition and physical properties through MAT. | Built with `ENABLE_MAT=ON`. |
| [`hdf5`](#hdf5-collection) | Read datasets and attributes, including raw values from NetCDF-4 files. | Native `snt-dip-hdf5` adapter linked. |

Collections are absent by default. Before parsing, explicitly call
`parser.load_functions("collection_name")` in C++ or Python, or pass
`--functions collection_name` to `snt dip parse`. Each selected collection uses
the same registry and argument evaluation as application-defined callbacks.
Value functions work directly and inside numerical/logical expressions;
node-producing functions remain limited to imports and tables.

Loading a collection twice is harmless. Unknown collections and collections
unavailable in a build produce errors. A function-name collision leaves the
registry unchanged. Additional collections follow the same loading rules and
can be added to this list without changing function-call syntax. The DIP native
guide documents each collection's complete signatures and limits.

### Materials collection

Enable `materials` to use MAT functions:

```DIPL
formula str = "H2O"
mass float = mat_substance_component_mass({?formula}) u
water mat_substance({?formula})
```

The scalar call fills `mass`; the node import generates properties including
`water.component_mass`, `water.protons`, and `water.electrons`.
`mat_element` and `mat_material` provide corresponding operations.

Earlier SNT versions registered MAT functions automatically; callers must now
explicitly enable `materials`.

### HDF5 collection

Enable `hdf5` to read values from HDF5 files:

This collection requires the native HDF5 adapter and provides
`hdf5_dataset(filename, "/dataset/path")` and
`hdf5_attribute(filename, "/object/path@attribute")`, usable as direct values
and in numerical/logical expressions. Use `/@attribute` for root attributes
and `@@` for a literal `@` in attribute selectors. Reads return raw typed values
and shapes, including from NetCDF-4 files, without interpreting scientific
metadata such as fill values, scaling, units, or calendars. See the DIP native
guide for supported types, path handling, and reader limits.

## Function Results

A function can be used either as a **value injection** or as a **node import**.

When used as a value injection, the function MUST return a value compatible with the declared DIPL node type. In the reference implementation, this is represented by `dip::ValueNodeData`.

When used as a node import, the function MUST return a list of nodes. In the reference implementation, this is represented by `dip::ValueNode::ListType`.

The function result MUST therefore match the syntactic context in which the function is invoked. An incompatible result MUST cause evaluation to fail.

## Evaluation and Errors

Function calls are evaluated during parsing, as specified by the implementation.

Evaluation MUST fail if:

* the function cannot be resolved;
* an argument cannot be parsed or resolved to a value node;
* the function execution results in an error; or
* the returned value is incompatible with the expected DIPL type or result context.

Implementations SHOULD provide diagnostic information identifying the function and the cause of the failure.

Unless explicitly specified otherwise by the function or implementation, function evaluation SHOULD be deterministic.
