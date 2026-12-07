"""Small Breathe rendering fixes for C declarations used by this project."""

import re

from breathe.renderer.sphinxrenderer import SphinxRenderer


_FUNCTION_POINTER = re.compile(r"^(?P<result>.+?)\s*\(\*\)$")
_original_visit_typedef = SphinxRenderer.visit_typedef


def _visit_typedef(self, node):
    """Render function-pointer typedefs as valid typedef declarations.

    Doxygen 1.18 reports a function-pointer typedef's type as ``int(*)`` and
    its arguments separately. Breathe then joins them as ``int(*) name(...)``,
    which is not a valid C or C++ declaration. Reconstruct the declarator so
    the Sphinx C++ domain can parse it without warnings.
    """

    type_text = "".join(part.astext() for part in self.render(node.get_type()))
    match = _FUNCTION_POINTER.match(type_text)
    args = node.get_argsstring()
    if not match or not args:
        return _original_visit_typedef(self, node)

    names = self.get_qualification()
    names.append(node.get_name())
    name = self.join_nested_name(names)
    declaration = f"{match.group('result').strip()} (*{name}){args}"
    return self.handle_declaration(node, declaration)


def setup(app):
    SphinxRenderer.visit_typedef = _visit_typedef
    return {"version": "1.0", "parallel_read_safe": True, "parallel_write_safe": True}
