"""Render implementation feature matrices from the shared documentation catalog."""

from __future__ import annotations

import json
import re
from pathlib import Path

from docutils import nodes
from docutils.parsers.rst import directives
from docutils.statemachine import StringList
from sphinx.util.docutils import SphinxDirective


STATUS_LABELS = {
    "yes": "✓",
    "partial": "◐",
    "no": "—",
}


class FeatureMatrixDirective(SphinxDirective):
    """Generate a module support table from ``_data/feature_matrix.json``."""

    required_arguments = 1
    optional_arguments = 0
    final_argument_whitespace = False
    has_content = False
    option_spec = {"class": directives.class_option}

    def run(self):
        module = self.arguments[0].strip()
        catalog_path = Path(self.env.srcdir) / "_data" / "feature_matrix.json"
        self.env.note_dependency(str(catalog_path))
        try:
            catalog = json.loads(catalog_path.read_text(encoding="utf-8"))
            spec = catalog[module]
        except FileNotFoundError as error:
            raise self.error(f"feature matrix catalog is missing: {catalog_path}") from error
        except json.JSONDecodeError as error:
            raise self.error(f"feature matrix catalog is not valid JSON: {error}") from error
        except KeyError as error:
            raise self.error(f"feature matrix module is not defined: {module}") from error

        interfaces = spec["interfaces"]
        features = spec["features"]
        interface_ids = [item["id"] for item in interfaces]
        if len(interface_ids) != len(set(interface_ids)):
            raise self.error(f"feature matrix {module!r} repeats an interface id")
        for interface in interfaces:
            if not interface.get("label"):
                raise self.error(f"feature matrix {module!r} has an interface without a label")
        feature_ids = []
        for feature in features:
            feature_id = feature.get("id", "")
            label = feature.get("label", "")
            doc = feature.get("doc")
            description = feature.get("description", "")
            support = feature.get("support", {})
            if not re.fullmatch(rf"{re.escape(module.upper())}-\d{{2}}", feature_id):
                raise self.error(
                    f"feature matrix {module!r} has an invalid feature id: {feature_id!r}"
                )
            feature_ids.append(feature_id)
            if not label or not doc or not description.strip():
                raise self.error(f"feature matrix {module!r} has an incomplete feature")
            if "example" in feature:
                example = feature["example"]
                if (
                    not isinstance(example, dict)
                    or set(example) != {"language", "code"}
                    or not example["language"]
                    or not example["code"].strip()
                ):
                    raise self.error(
                        f"feature {feature_id!r} in {module!r} has an invalid example"
                    )
            missing = set(interface_ids) - set(support)
            extra = set(support) - set(interface_ids)
            if missing or extra:
                raise self.error(
                    f"feature {feature_id!r} in {module!r} has mismatched support keys: "
                    f"missing={sorted(missing)}, extra={sorted(extra)}"
                )
            unknown = set(support.values()) - set(STATUS_LABELS)
            if unknown:
                raise self.error(
                    f"feature {feature_id!r} in {module!r} uses unknown statuses: {sorted(unknown)}"
                )
        if len(feature_ids) != len(set(feature_ids)):
            raise self.error(f"feature matrix {module!r} repeats a feature id")

        classes = "feature-matrix"
        if self.options.get("class"):
            classes += " " + " ".join(self.options["class"])
        widths = spec.get("widths", [8] + [92 // len(interfaces)] * len(interfaces))
        if len(widths) != len(interfaces) + 1:
            raise self.error(f"feature matrix {module!r} widths do not match its columns")

        lines = [
            ".. container:: feature-matrix-scroll",
            "",
            f"   .. list-table:: {spec['caption']}",
            "      :header-rows: 1",
            f"      :class: {classes}",
            f"      :widths: {' '.join(str(width) for width in widths)}",
            "",
            "      * - ID",
        ]
        for interface in interfaces:
            if interface.get("doc"):
                lines.append(f"        - :doc:`{interface['label']} <{interface['doc']}>`")
            else:
                lines.append(f"        - {interface['label']}")
        for feature in features:
            anchor = feature_anchor(feature["id"])
            lines.append(f"      * - :ref:`{feature['id']} <{anchor}>`")
            for interface_id in interface_ids:
                lines.append(f"        - {STATUS_LABELS[feature['support'][interface_id]]}")
        lines.extend(
            [
                "",
                ".. note::",
                "   **Support key:** ✓ means the interface supports the complete workflow;",
                "   ◐ means it supports a restricted form, documented under that interface's",
                "   *Current limitations and differences*; — means no direct API, command, or",
                "   user-interface operation is available.",
                "",
            ".. rubric:: Feature details",
                "",
                "Each ID from the table identifies one implementation workflow, its user-facing",
                "value, a canonical description, and, where useful, a minimal example.",
            ]
        )

        for feature in features:
            lines.extend(
                [
                    "",
                    f".. _{feature_anchor(feature['id'])}:",
                    "",
                    f".. rubric:: {feature['id']} — {feature['label']}",
                    "",
                    feature["description"],
                    "",
                    f"See :doc:`{feature['label']} <{feature['doc']}>`.",
                ]
            )
            example = feature.get("example")
            if example:
                lines.extend(["", f".. code-block:: {example['language']}", ""])
                lines.extend(f"   {line}" if line else "" for line in example["code"].splitlines())

        container = nodes.Element()
        self.state.nested_parse(StringList(lines), self.content_offset, container)
        return list(container.children)


def feature_anchor(feature_id: str) -> str:
    """Return the stable Sphinx label for a feature row."""

    return f"feature-{feature_id.lower()}"


def setup(app):
    app.add_directive("feature-matrix", FeatureMatrixDirective)
    return {
        "version": "1.0",
        "parallel_read_safe": True,
        "parallel_write_safe": True,
    }
