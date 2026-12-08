"""Render parallel, language-specific examples as compact tabs."""

from __future__ import annotations

import re

from docutils import nodes
from docutils.parsers.rst import directives
from sphinx.util.docutils import SphinxDirective


DEFAULT_LANGUAGES = {
    "c": "c",
    "c abi": "c",
    "c++": "cpp",
    "cli": "bash",
    "cmake": "cmake",
    "cpp": "cpp",
    "javascript": "javascript",
    "js": "javascript",
    "python": "python",
    "rest": "http",
    "rust": "rust",
    "web": "javascript",
    "web/js": "javascript",
}


def language_class(language: str) -> str:
    """Return a CSS-safe class token for a code language."""

    token = re.sub(r"[^a-z0-9]+", "-", language.lower()).strip("-")
    return f"snt-code-tab-language-{token or 'text'}"


class CodeTabDirective(SphinxDirective):
    """Add one titled code panel to a surrounding ``code-tabs`` group."""

    required_arguments = 1
    optional_arguments = 0
    final_argument_whitespace = True
    has_content = True
    option_spec = {
        "language": directives.unchanged,
        "linenos": directives.flag,
        "note": directives.unchanged,
    }

    def run(self):
        label = self.arguments[0].strip()
        language = self.options.get("language", DEFAULT_LANGUAGES.get(label.lower(), label.lower()))
        if not language:
            raise self.error("code-tab requires a language")
        if not self.content:
            raise self.error("code-tab requires code content")

        panel = nodes.container(classes=["snt-code-tab", language_class(language)])
        title = nodes.paragraph(label, label, classes=["snt-code-tab-title"])
        panel += title

        note = self.options.get("note", "").strip()
        if note:
            panel += nodes.paragraph(note, note, classes=["snt-code-tab-note"])

        code = "\n".join(self.content)
        literal = nodes.literal_block(code, code, classes=["highlight", language])
        literal["language"] = language
        literal["linenos"] = "linenos" in self.options
        self.set_source_info(literal)
        panel += literal
        return [panel]


class CodeTabsDirective(SphinxDirective):
    """Group ``code-tab`` children and move the canonical language first."""

    required_arguments = 0
    optional_arguments = 0
    has_content = True
    option_spec = {"default": directives.unchanged}

    def run(self):
        group = nodes.container(classes=["snt-code-tabs"])
        self.state.nested_parse(self.content, self.content_offset, group)

        tabs = [
            child for child in group.children
            if isinstance(child, nodes.container) and "snt-code-tab" in child.get("classes", [])
        ]
        if not tabs:
            raise self.error("code-tabs requires at least one code-tab child")

        default = self.options.get("default", "cpp").lower()
        default_class = language_class(default)
        for index, tab in enumerate(tabs):
            if default_class in tab["classes"]:
                if index:
                    group.children.remove(tab)
                    group.children.insert(0, tab)
                break

        serial = self.env.new_serialno("snt-code-tabs")
        group["ids"].append(f"snt-code-tabs-{serial}")
        return [group]


def setup(app):
    app.add_directive("code-tabs", CodeTabsDirective)
    app.add_directive("code-tab", CodeTabDirective)
    app.add_css_file("code-tabs.css")
    app.add_js_file("code-tabs.js")
    return {
        "version": "1.0",
        "parallel_read_safe": True,
        "parallel_write_safe": True,
    }
