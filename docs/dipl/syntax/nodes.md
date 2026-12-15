# Nodes

The DIPL language distinguishes three different ways to create a parameter, depending on which parts of the parameter node are specified.
A parameter can be fully [defined](nodes.md#definition), meaning that all node components—name, type, value, and optionally shape and units—are provided.
Alternatively, a parameter can be [declared](nodes.md#declaration) by specifying only its name, type, and optional shape/units.
After a parameter has been either defined or declared, its value component can be [modified](nodes.md#modification).
Additionally, nodes can be ordered into a [hierarchical](#hierarchy) structure by using indents.

## Definition

All members of definition are separated with at least one empty space, and their order is not interchangeable.

**Indentation** is at the beginning of a line and it determines node [hierarchy](nodes.md#hierarchy).
Every new indentation level should be separated by two empty spaces.

Node **names** are formed from letters, numbers, underscores and hyphens.
Dots have a special function in names, because they separate atomic (parent and child) node names.

There are four main **data types** in DIPL that are based on data types used in Python language: boolean (``bool``), integer (``int``), float (``float``) and string (``str``).

Node **values** are separated from the left-hand members by an equal sign.
Unquoted values consist only of non-whitespace characters.
If a value contains spaces, it must be enclosed in double quotes.
If a node value spans multiple lines, a [block](values.md#blocks) must be used.
A node value may be continued on the following line by placing an equal sign at the beginning of a line indented exactly two spaces further than the node definition.
DIPL parameter values are described in detail in a [separate section](values.md).

```DIPL
street str = "Fifth Avenue"
number int = 350
sizes float
  = [3.14, 2.718, -1.25, 0.577, 42.0, -7.5, 1.618, 0.001, 12.345, -0.333]
```

The two data types that support **units** are integers and floats.
Units are written directly after a node value and are separated with an empty space.
More detailed description of units is given in a chapter about [units](units.md).
In this subsection, we only describe basic syntax with respect to the nodes.

```DIPL
weight int = 87 kg
height float = 185 cm
```

**Comments** are always at the end of lines and start with a hash sign.
It is also possible to use comments on empty lines to describe the code.

```DIPL
resolution int = 32  # low resolution
```

## Modification

The first occurrence of a node is called a definition.
All subsequent occurrences of a node with the same name are called modifications.
The last modification is the one used in the parameter output.
The data type of node needs to be set in each definition; however, it can be omitted in subsequent modifications.
If a node is a dimensional parameter, units have to be set in a definition.
One can use different units of the same dimension in modifications; however, the final value of the node will always be converted into units set by the definition.

``` DIPL
size float = 70 cm    # definition
size float = 80 cm    # modifying only value
size = 90 cm          # omitting datatype
size = 100            # omitting units
size = 1 pc           # using different units of length

# Final parameter value is:
# size = 3.086e18 cm  
```

## Declaration

Declaration in DIPL is a special case of definition where equal sign and value part is not specified.
The value must be later set in subsequent DIPL code using modifications, otherwise code will not be valid.
Similarly to definitions, modification units are automatically converted to their declared units.

``` DIPL
weight float kg   # declaration
weight = 2.3 t    # modification

# Final parameter value is:
# weight = 2.3e3 kg
```

## Hierarchy

DIPL nodes are organized in a hierarchical way using indentation, i.e. number of empty spaces before nodes.
**Parent** nodes have lower indentation as their **children** nodes.
**Siblings** are nodes which share a common parent and indentation level.
Multiple levels of hierarchy are also allowed, and there can be empty lines between the nodes.
The number of empty spaces for each indentation level is two and tabs are not permitted.

### Value nodes

``` DIPL
grandfather str = "John"   # parent of Peter and Cintia
  father str = "Peter"     # John's child, Cintia's sibling
                           # Ben's and Lucia's parent
    son str = "Benjamin"   # Peter's child
    daughter str = "Lucia" # Peter's child
  aunt str = "Cintia"      # John's child, Peter's sibling
```

Both parent and children nodes can be either definitions, modifications or declarations.
Value nodes may have child nodes, but they cannot apply schemas themselves.
Schema application is reserved for groups and collection items; a schema may, in
turn, define value nodes and child containers.
Nodes in the above example are equivalent to the fully-qualified **path notation** given below.

``` DIPL
grandfather str = "John"  
grandfather.father str = "Peter"     
grandfather.father.son str = "Benjamin"   
grandfather.father.daughter str = "Lucia" 
grandfather.aunt str = "Cintia"  
```
### Container nodes

Besides basic value nodes, DIPL supports three types of container nodes.

| Structure | Example    | Semantics                      | Similar in C++ | Similar in Python |
|-----------|------------|--------------------------------|----------------|-------------------|
| Group     | `foo`      | Named child nodes              | `struct`       | `@dataclass`      |
| Map       | `foo[key]` | Child nodes addressed by key   | `std::map`     | `dict`            |
| List      | `foo[]`    | Child nodes addressed by index | `std::vector`  | `list`            |

Unlike value nodes, container nodes do not directly hold values. Instead, they organize child nodes into hierarchical structures. Depending on the container type, child nodes are addressed by name, key, or index.

**Groups**

Nodes may be organized into logical hierarchies using a special container node called a **group**.

Unlike value nodes, group nodes do not directly store values. Their sole purpose is to organize child nodes into a logical structure. The group's name becomes part of the fully-qualified path of all descendant nodes.

During parsing, node names are expanded into fully-qualified paths by prepending the names of all parent groups, separated by dots (`.`).

Node names may themselves contain dot-separated path segments. Both hierarchical notation and explicit path notation are equivalent and may be freely combined.

```DIPL
family                          # group node
  father str = "Peter"
    son str = "Benjamin"        # hierarchical notation

  father.daughter str = "Lucia" # mixed notation

family.aunt.dog str = "Lassie"  # explicit path notation
```

The example above produces the following fully-qualified node paths:

```DIPL
family.father = "Peter"
family.father.son = "Benjamin"
family.father.daughter = "Lucia"
family.aunt.dog = "Lassie"
```

**Collections**

Collections extend group nodes to represent associative and sequential data structures.

Explicit declaration of a map or list collection is optional and is used when
defining collection [schemas](schemas.md), constraining collection size, or
both. A collection can be explicitly declared by adding the corresponding data
type keyword immediately after the group node name:

```DIPL
cars map    # declaration of a map collection
ships list  # declaration of a list collection
```

A declaration MAY add a shape after the collection keyword. Shape notation is
the same as for arrays, including exact values and open ranges:

```DIPL
labels map[3]       # exactly three map members
labels map[3:]      # at least three map members
labels map[:8]      # at most eight map members
grid list[2,2]      # two-by-two matrix of list items
grid list[2,:2]     # two rows, each with up to two columns
```

A map shape has exactly one dimension and constrains only the number of map
members. It does not constrain member keys. A list shape may have any number of
dimensions. Each list item is addressed by one coordinate per dimension.
List coordinates are non-negative decimal integers. Leading zeros do not
change a list coordinate's identity; map keys retain their exact spelling.

An explicitly declared list is dense: every coordinate within the finalized
extent shall be defined exactly once. A missing coordinate, duplicate
coordinate, out-of-range coordinate, or coordinate with the wrong number of
dimensions is invalid. Open ranges are finalized from the declared item
coordinates and then checked against the declared bounds. List items are
enumerated in row-major order, with the last coordinate varying fastest.
Exact axes retain their declared extents, including in an empty grid such as
`list[2,0,3]`. A zero extent makes the grid empty; every position in a nonempty
grid must have an item.

In most cases, explicit declaration is unnecessary. 
A collection is implicitly established by its first item. 
A collection item is specified by appending square brackets to the node name:

- `name[key]` denotes an item in a keyed collection (**map**). A nonempty
  selector used before any collection declaration establishes a map.
- `name[]` appends an item to a one-dimensional indexed collection (**list**).
  Item indices are assigned implicitly, starting at `0`. A list established
  only by `[]` is append-only: explicit coordinates can reference existing
  items but do not add new ones.
- For a list declared with `list`, `name[0]`, `name[0,1]`, and `name[1,2,0]`
  denote list items at explicit coordinates and add them when missing. A
  one-dimensional list accepts a single index; a multidimensional list
  requires exactly one index per dimension.

A collection path shall use a consistent collection type. 
Once a collection has been established as keyed or indexed, all subsequent items at the same path shall use the same collection type. 
Mixing keyed and indexed items within a single collection is not permitted.

Collections may be nested.

Collection selectors are interpreted according to the type of the referenced collection.

When resolving a fully-qualified path, all parent collections shall already exist.
Since the container type of each parent node is therefore known, selectors of the form `[value]` can be unambiguously interpreted either as map keys or list indices.

Only the final path segment may create a new node or collection item.
Collection items are container nodes: they cannot declare a DIPL value directly.
Place typed value nodes beneath the item group instead.

```DIPL
basket                      # group

  food map                  # declaration (optional)

  food[vegetables]          # keyed collection
    carrots float = 0.5 kg
    potatoes float = 2 kg

  food[fruits]
    apples int = 3
    water_melons int = 1

    berries list            # declaration (optional)

    berries[]               # indexed collection
      name str = "strawberry"
      weight float = 300 g

    berries[]
      name str = "cherry"
      weight float = 500 g
```

Equivalent fully-qualified path notation:

```DIPL
basket.food[vegetables].carrots float = 0.5 kg
basket.food[vegetables].potatoes float = 2 kg

basket.food[fruits].apples int = 3
basket.food[fruits].water_melons int = 1

basket.food[fruits].berries[0].name str = "strawberry"
basket.food[fruits].berries[0].weight float = 300 g

basket.food[fruits].berries[1].name str = "cherry"
basket.food[fruits].berries[1].weight float = 500 g
```

Equivalent JSON representation:

```json
{
  "basket": {
    "food": {
      "vegetables": {
        "carrots": 0.5,
        "potatoes": 2.0
      },
      "fruits": {
        "apples": 3,
        "water_melons": 1,
        "berries": [
          {
            "name": "strawberry",
            "weight": 300
          },
          {
            "name": "cherry",
            "weight": 500
          }
        ]
      }
    }
  }
}
```

Collection items are accessed and modified in the same manner as regular
nodes. For indexed collections, the complete item coordinate shall be
specified explicitly.

```DIPL
basket.food[fruits].apples = 3
basket.food[fruits].berries[1].weight = 250 g
```

A multidimensional list uses the same dense shape notation as an array. Its
items remain sibling collection-item groups rather than indented array values:

```DIPL
$schema cell
  value int

grid list[2,2] : cell

grid[0,0]
  value = 1

grid[0,1]
  value = 2

grid[1,0]
  value = 3

grid[1,1]
  value = 4
```

The resulting item coordinates are `[0,0]`, `[0,1]`, `[1,0]`, and `[1,1]` in
row-major order. They can be referenced or modified with the same coordinate
syntax:

```DIPL
selected int = {?grid[1,0].value}
grid[1,1].value = 5
```
