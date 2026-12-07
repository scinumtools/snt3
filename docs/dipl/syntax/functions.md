# Functions

DIPL allows host-provided functions to supply values and generate nodes.
Function calls use the same language syntax regardless of how the host provides
them. The function names in the examples below are illustrative host functions.

## Function Calls

A function call consists of a function name followed by parentheses containing
an optional list of positional arguments:

```DIPL
side float = 5 cm
volume float = fn_volume({?side}) cm3
prime bool = is_prime(17)
message str = describe_value({?side})

# A node-producing function supplies nodes beneath this path.
parameters fetch_params()
```

A value-producing function may be used in a node value or an expression.
A node-producing function may be used as a node import or to supply a table.
The result MUST be compatible with the context of the call.

## Function Arguments

Each invocation has access to the environment of nodes available at its point
of evaluation. The host interface used to expose that environment is outside
the scope of the language.

A direct call outside an expression wrapper accepts references to individual
value nodes and string, number, or boolean literals. Arguments MUST be resolved
before the function is invoked and supplied in source order.

```DIPL
scale float = 10 cm
result float = calculate({?scale}, 2)
```

A referenced argument supplies an independent snapshot of the value node,
preserving its type, value, shape, units, and metadata. Absolute,
source-qualified, and relative value references follow the normal reference
resolution rules. The referenced node MUST already be available at the
invocation point. Arrays and explicitly typed `none` values may be passed by
reference. A sliced reference supplies the selected value with its resulting
shape. Passing a reference constitutes a read of that node.

A literal argument supplies an unnamed temporary value with the literal's type
and optional units. For example, `calculate(3 cm, 2)` supplies a dimensional
number followed by an integer. Changes to an argument snapshot MUST NOT change
the referenced node.

Whitespace and line breaks may surround argument separators. Empty argument
lists are valid; missing arguments and trailing commas are invalid. Direct
calls do not accept bare names, raw source references, subtree references,
array literals, untyped `none`, argument expressions, or nested calls. Use a
value-node reference for a previously evaluated value, or place a value call
inside an expression wrapper as described below.

The function is responsible for validating its argument count and accepted
types. Incompatible arguments MUST cause evaluation to fail.

### Calls inside expressions

A value function may appear inside a parenthesized numerical or logical
expression. Its arguments may contain nested value-function calls and
operations valid in that expression context:

```DIPL
scale float = 10 cm
result float = (2 * calculate({?scale}, transform(3))) cm
accepted bool = (is_valid(classify({?result})) && true)
```

Arguments evaluate eagerly in source order before their containing call.
Each evaluated argument retains its type, shape, and units. Expression
arguments represent computed values; declaration paths and descriptive
metadata are not part of those values. Direct reference arguments outside an
expression wrapper retain the snapshot behavior described above.

Undefined expression arguments and undefined function results MUST cause
evaluation to fail. Node-producing functions MUST NOT be used as expression
operands. String arguments use the ordinary string syntax, including escaped
quotes; commas and parentheses inside strings are part of the string value.
Function calls do not change the precedence of the surrounding operators.

## Function Availability

The host determines which function names are available during evaluation.
Calling an unavailable function MUST cause evaluation to fail. A function's
availability does not change the syntax of its calls or its result context.

Hosts may organize related functions into collections. Function registration,
collection selection, and the set of supplied functions are host configuration.

## Function Results

A value-producing function MUST return a value compatible with the declared
node type or the surrounding expression. Values retain their types, shapes,
and units and follow the normal language rules for assignment and unit
conversion.

A node-producing function MUST return nodes compatible with its import or
table context. An incompatible result MUST cause evaluation to fail.

## Evaluation and Errors

Function calls are evaluated while processing the document, using the
currently available environment.

Evaluation MUST fail if:

* the function cannot be resolved;
* an argument cannot be parsed or resolved to a value;
* the function execution reports an error; or
* the returned value is incompatible with the expected type or result context.

Diagnostics SHOULD identify the function and the cause of the failure.
Unless the function explicitly specifies otherwise, evaluation SHOULD be
deterministic for the same arguments and environment.
