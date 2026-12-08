.. _exs-concepts:

Concepts and model
==================

EXS separates expression infrastructure from domain semantics. The solver
recognizes operators, converts operands into an atom type, and applies
registered evaluation steps. The atom and operator implementations decide what
the values and operations mean.

.. _exs-core-objects:

Core objects
------------

Atom
    An atom is the value type produced while parsing an operand and consumed by
    operators. The default ``snt::exs::Atom`` stores a numeric-or-Boolean
    variant. A custom atom can own strings, arrays, or application values.

``Solver<Atom, Settings>``
    The solver owns an operator list and a step list, tokenizes an expression,
    and evaluates it into an atom. Constructing it without arguments installs
    the built-in atom, operators, and steps.

``OperatorList``
    Registers operator implementations by operation type. Append order is the
    order in which the solver recognizes symbols while tokenizing, so
    overlapping symbols must be ordered explicitly.

``StepList``
    Defines the evaluation passes. Earlier steps run first and therefore control
    precedence. An operator is usable only when it is both registered and
    included in a matching step category.

Settings
    A settings object can accompany a solver. It is copied by the solver and
    passed to atom parsing and operator callbacks, allowing application data to
    participate without becoming part of the expression syntax.

``CompositionGraph``
    An optional graph records operand, operator, and group nodes for an
    expression. It describes syntax and operation nesting; it does not evaluate
    a second time or add domain-specific meaning.

.. _exs-evaluation-model:

Evaluation model
----------------

Evaluation proceeds by scanning operands and operators, converting each
operand with the atom's ``from_string`` function, then applying the configured
steps in order. A step may change an atom in place, consume child atoms, or
produce a grouped result. The final token must reduce to one atom.

PUQ, DIP, and other expression-based modules use this mechanism with their own
atom and operator definitions. They do not reimplement tokenization or the
step engine for each language.

.. _exs-evaluation-path:

Evaluation path
---------------

``snt::exs::Solver`` evaluates an expression into an atom. The default
``snt::exs::Atom`` handles numeric and Boolean values, and the default solver
registers arithmetic, comparison, logical, grouping, and mathematical
operators with an evaluation order.

.. code-block:: cpp

   #include <snt/exs/solver.h>

   snt::exs::Solver<snt::exs::Atom> solver;
   auto result = solver.eval("23 * 34.5 + 4");
   result.print();  // Output: 797.5

The ``eval`` call tokenizes the input, converts operands through
``Atom::from_string``, applies the configured operations, and returns the final
atom. Constructing a solver without arguments uses its built-in operator
registry and evaluation steps. Link an application that uses this API against
``snt-exs``.

.. _exs-composition-graph:

Composition graphs
------------------

Pass a ``CompositionGraph`` to ``eval`` when a caller also needs the structure
of an expression. The return value remains the evaluated atom; the graph is
filled through the optional argument. The graph contains operand, operator,
and group nodes. Each node's ``children`` are node indices in source order;
``root`` identifies the final expression. Operand ``text`` contains the
original operand token, while operator and group ``text`` contains the
registered operator name.

The :ref:`expression-structure workflow <exs-workflow-graph>` shows the
complete call and its result. For example, ``1 + 2 * 3`` becomes this nested
structure::

   add
   ├── 1
   └── mul
       ├── 2
       └── 3

Thus ``add`` combines the operand ``1`` with the result of ``mul(2, 3)``.
The edges show which items each operation acts on, as well as how the
operations nest.

``eval`` with a graph argument records the operations performed by the same
tokenization and evaluation path used by ``eval``; it does not parse the
expression a second time. The standalone ``build_composition_graph`` shares
the lexical scan and configured reduction steps, but does not evaluate atoms.

The graph describes syntax, including both arms of a conditional expression.
It does not identify DIP references, record which branch was selected, or
store evaluated intermediate values. Callers can interpret operand text in
their own domain. Ordinary ``eval`` does not build a graph.

For a runnable project, see the :doc:`DefaultSolver example
<../../examples/exs>`.

Continue with :doc:`Getting started <getting-started>`, then use
:doc:`Workflows <workflows>` for the common task sequences. To change which
operators are available or how they are ordered, continue with
:doc:`Operators and evaluation order <operators-and-order>`.
