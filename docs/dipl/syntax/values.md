# Values

## Empty values

Similarly, as in Python, DIPL parameters can also be set empty using a special keyword ``none``.
Operations with empty parameters conform to basic Python rules and may lead to corresponding warnings, or errors.
DIPL parameters with ``none`` values are considered to be fully defined, rather than only declared.

An explicit ``none`` MUST be accepted for scalar and array nodes, including
arrays with fixed dimensions or positive minimum dimension sizes. It denotes
the absence of a value and has no array shape. The node's declared type,
dimension ranges, and units MUST be preserved; dimension constraints apply
when an actual array value is assigned. These rules also apply to schema
defaults and override replacements.

``none`` is distinct from ``[]``, which is an array containing zero elements
and MUST satisfy the declared dimension ranges. This does not introduce
support for missing individual array elements.

```DIPL
john
  car str = none
matrix float[2,3] = none
samples int[3:] = none
```

## Scalars

Nodes with a single boolean, number or string value are called scalar nodes.
If a node is scalar at its definition, it can be modified only with one value, or as empty.
Example of scalar node values were already shown in section about [data types](datatypes.md#standard-data-types).

```DIPL
hair bool = false
name str = "John"
age int = 73
height float = 173 cm
```

## Arrays

Nodes can also store multiple values in arrays.
Dimensionality of such arrays have to be specified next to the type using bracket notation.

**Dimensionality of arrays**

| Example,        | Description                                              |
|-----------------|----------------------------------------------------------|
| ``[:]``         | Array can have arbitrary number of values                |
| ``[3:]``        | Array must have minimum of 3 values                      |
| ``[:5]``        | Array must have maximum of 5 values                      |
| ``[1:4]``       | Array must have between 1 and 4 values                   |
| ``[6:,:8,2:7]`` | Settings of individual dimensions are separated by comma |

Parsing of array values is handled by a custom parser that extracts individual values and array shape.
Final values of nodes are automatically validated according to defined conditions.

``` DIPL
data1 bool[4]   = [true,false,false,true]  # exactly four values
data2 int[:]    = [0,1,2,3,4,5,6]          # any number of values
data3 float[3:] = [0,1.34,1.34e4]          # at least 3 values
data4 float[:4] = [0,1.34,1.34e4]          # maximum of 4 values
data4 str[3:4]  = ["John","Peter","Simon"] # between 3 and 4 values
```

Multiple values above are written in a tight notation without empty spaces in between the values.
Loose notation, with empty spaces, is also permitted.
Additionally, arrays can be parsed from string values, wrapped into double quotes.

``` DIPL
data1 bool[4]   = [true, false, false, true]
data2 int[4]    = "[1, 2, 3, 4]"
data3 str[3:4]  = "[\"John\", \"Peter\", \"Simon\"]"
```

Multidimensional arrays are defined similarly using nested bracket notation.
Irregular array shapes, in which items along the same dimension contain different numbers of elements, are not allowed.
Array values may span multiple lines.

``` DIPL
matrix int[2,3] = [
  [0,1,2],
  [3,4,5]
]
```

Node units apply to all values in an array.

``` DIPL
mass float[2:,:2] = [[25,50],[34.2,95.1],[1e3,1e4]] kg
```

## Blocks

If node values are large or span multiple lines, block notation can be used. 
Block notation encloses values in triple quotation marks, similarly to Python. 
For numerical data types, units can be specified after the closing quotation marks.

An important advantage of parsing arrays from strings is that large datasets can be imported from external files using raw imports. 
See the chapter on references for more information.

``` DIPL
# velocity field
velocity int[4,4] = """
[[ 0, 1, 2, 4],
 [ 5, 6, 7, 8],
 [ 9,10,11,12],
 [13,14,15,16]]
""" km/s   # units are optional for numerical data types

# large text
text str = """
This simulation models the transport of a passive scalar
in a three-dimensional domain. The numerical solver uses
a finite-volume discretization with configurable spatial
and temporal resolution.

Input parameters define the computational domain,
boundary conditions, material properties, and solver
settings. Physical units and parameter constraints are
validated before the simulation begins.
"""
```

## Tables

When working with large amounts of data, presenting the information in a table can be more concise and easier to read.
For this purpose, a dedicated node type called ``table`` is provided.
This data type parses DIPL nodes from tabulated datasets that are supplied as a block value.
As a convention, imported tabulated data files should have an extension ``.dipt``.

The table structure closely resembles the standard CSV format but uses a specialized header syntax. 
The table header contains node declarations corresponding to the columns of the table. 
Each declaration must begin on a new line and must not be indented.

The table data section is separated from the header by a line containing three minus signs (`---`). 
Within the table body, individual values are separated by a single space. 
Alternative delimiters can be specified using the `!delimiter` node option, as described in the chapter on node properties.

``` DIPL
output table = """
snapshot int
time float s
intensity float W/m2
---
0 0.234 2.34
1 1.355 9.4
2 2.535 3.4
3 3.255 2.3
4 4.455 23.4
"""
```

Table notation above is equivalent to:

``` DIPL
output
  snapshot int[5] = [0,1,2,3,4]
  time float[5] = [0.234,1.355,2.535,3.255,4.455]
  intensity float[5] = [2.34,9.4,3.4,2.3,23.4] W/m2
```

> [!NOTE]
> Table nodes can be declared similarly to other value nodes and defined later.
> This is especially useful when using `schemas`.
