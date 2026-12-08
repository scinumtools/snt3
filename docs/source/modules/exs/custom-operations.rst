.. _exs-custom-atoms:

Custom atoms and operations
===========================

To extend EXS, define an atom for the values your expression language uses,
define an operator implementation, then register its type and add an
evaluation step. The :doc:`CustomSolver example <../../examples/exs>`
implements ``len(...)`` over string atoms and uses the built-in ``<``
operator to compare lengths.

The example allocates a new operator ID after the built-in IDs and derives a
one-argument group operator. This excerpt uses the example's ``CustomAtom``:

.. code-block:: cpp

   enum CustomOperatorType { LENGTH_OPERATOR = snt::exs::NUM_OPERATOR_TYPES };

   class OperatorLength : public snt::exs::OperatorGroup<1> {
   public:
       OperatorLength()
           : OperatorGroup<1>("len", {"len", "(", ")", ","}, LENGTH_OPERATOR) {}

       void operate_group(snt::exs::TokenListBase* tokens) override {
           auto argument = tokens->get_left();
           auto* atom = static_cast<CustomAtom*>(argument.atom);
           atom->custom_length();
           tokens->put_left(argument);
       }
   };

``OperatorGroup<1>`` parses one argument between parentheses. The solver
evaluates that argument first, then ``operate_group`` changes the atom to its
length. The example's ``CustomAtom`` derives from
``snt::exs::AtomBase<CustomAtom, AtomValueType>``; it parses string operands
with ``from_string`` and implements ``custom_length`` and
``comparison_less`` for the example's value types.
For a different operation shape, derive from ``OperatorBase`` and override
``operate_unary``, ``operate_binary``, or ``operate_ternary`` as appropriate.
The chosen step category must match that override.

If a custom ``parse`` method retains state for a later ``operate_*`` call,
also override ``parse_for_composition``. It must consume the same expression
syntax without leaving evaluation-only state behind. The default
implementation calls ``parse`` directly. This hook is used by the standalone
``build_composition_graph`` pass; ``eval(expression, &graph)`` uses the normal
parse and operation methods.

Register the new operator and place its group operation before the comparison
step:

.. code-block:: cpp

   snt::exs::OperatorList operators;
   operators.append(snt::exs::LESS_OPERATOR,
                    std::make_shared<snt::exs::OperatorLess>());
   operators.append(LENGTH_OPERATOR, std::make_shared<OperatorLength>());

   snt::exs::StepList steps;
   steps.append(snt::exs::GROUP_OPERATION, {LENGTH_OPERATOR});
   steps.append(snt::exs::BINARY_OPERATION, {snt::exs::LESS_OPERATOR});

   snt::exs::Solver<CustomAtom> solver(operators, steps);
   auto result = solver.eval("apple < len(hospital)");

The complete atom and operator implementations are in the
`CustomSolver source <https://github.com/scinumtools/snt3/tree/main/examples/exs/CustomSolver>`_.
The :doc:`EXS examples <../../examples/exs>` also show arrays
(``ArraySolver``) and atoms that own ``std::unique_ptr`` values
(``UniquePtrSolver``). See :doc:`Solver settings <settings>` for passing
application data to atom parsing and operators.

.. _exs-variable-arity:

Named functions with variable arity
-----------------------------------

``OperatorFunction<Atom>`` reuses the group operator machinery to recognise
``name(argument, ...)`` calls. One operator can dispatch any number of function
names through an application-owned evaluator. Register an application-owned
operator ID and schedule it before operations that consume the result:

.. code-block:: cpp

   #include <snt/exs/operator_function.h>
   #include <snt/exs/solver.h>

   using namespace snt::exs;
   Solver<Atom> solver;
   constexpr int function_operator = NUM_OPERATOR_TYPES;
   solver.operators.append(function_operator,
       std::make_shared<OperatorFunction<Atom>>(function_operator, evaluate_function));
   solver.steps.steps.insert(solver.steps.steps.begin(),
                            {GROUP_OPERATION, {function_operator}});

The application supplies ``evaluate_function`` with this signature:

.. code-block:: cpp

   Atom evaluate_function(const std::string& name,
                          const OperatorFunction<Atom>::Arguments& arguments,
                          BaseSettings* settings);

Arguments are pointers to evaluated atoms in source order, valid during the
callback. The callback returns an owned result atom. It controls name lookup,
accepted argument counts, types, and errors; EXS does not require a particular
registry or depend on DIPL. Existing fixed-name operators take precedence when
recognised earlier in the operator list.

Calls support nested expressions, ASCII whitespace (including CRLF) before the opening parenthesis,
and zero arguments. Names use an identifier beginning with a letter or
underscore, followed by letters, digits, or underscores. Empty arguments and
trailing commas are rejected. Supporting string values requires a matching atom
type and an explicit quote policy on the solver's operator list:

.. code-block:: cpp

   solver.operators.quote_characters = "\"'"; // Accept double- and single-quoted operands.

The scanner and all ordinary and function groups use the same policy, so quoted
commas and parentheses remain intact even inside nested parentheses. Quotes are
preserved for the atom parser. The default empty policy treats quote characters
as ordinary operand symbols; registering a function does not change it. This
preserves domains such as PUQ's apostrophe unit symbols. Applications can enable
only double quotes with ``solver.operators.quote_characters = "\""`` while
keeping apostrophes as unit symbols. For standalone operator parsing, pass the
same quote characters as the second argument to ``Expression``.

Each operator token retains ``group_name`` and ``group_count``. Custom group
operators can read these through
``operate_group(tokens, settings, const Token& invocation)``. Existing
one-argument and settings-aware group evaluation methods continue to work.
Names and counts belong to each invocation, so nested calls with different
names and arities safely share one operator. Both evaluated and standalone
composition graphs retain those names and ordered argument children.

Arguments are evaluated eagerly. This facility does not add short-circuit
evaluation or make mutable solver instances safe for concurrent use.

The complete `FunctionSolver example
<https://github.com/scinumtools/snt3/tree/main/examples/exs/FunctionSolver>`_
registers ``sum``, ``twice``, and ``answer`` using a map in solver settings.
