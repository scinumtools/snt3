"""Render implementation feature matrices from module documentation catalogs."""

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

HASH_COMMENT_LANGUAGES = {
    "bash", "console", "cmake", "python", "shell", "sh", "yaml", "toml",
}

LEGACY_INTERFACES = {
    "bash": "cli",
    "c": "c",
    "console": "cli",
    "cpp": "cpp",
    "javascript": "web",
    "python": "python",
    "rust": "rust",
    "shell": "cli",
}


def output_marker(language: str) -> str:
    """Return the comment prefix used for example results."""

    return "# Output:" if language in HASH_COMMENT_LANGUAGES else "// Output:"


def validate_example(example, feature_id: str, module: str, interfaces, support):
    """Validate one feature example and return its interface id."""

    valid_keys = {"interface", "language", "code", "note"}
    required_keys = {"interface", "language", "code"}
    if (
        not isinstance(example, dict)
        or not required_keys.issubset(example)
        or set(example) - valid_keys
    ):
        raise ValueError(
            f"feature {feature_id!r} in {module!r} has an invalid example; "
            "examples require interface, language, and code, with an optional note"
        )
    interface_id = example["interface"]
    language = example["language"]
    code = example["code"]
    if interface_id not in interfaces:
        raise ValueError(
            f"feature {feature_id!r} in {module!r} uses an unknown example "
            f"interface: {interface_id!r}"
        )
    if support.get(interface_id) == "no":
        raise ValueError(
            f"feature {feature_id!r} in {module!r} has an example for unsupported "
            f"interface {interface_id!r}"
        )
    if not language or not isinstance(code, str) or not code.strip():
        raise ValueError(
            f"feature {feature_id!r} in {module!r} has an incomplete example"
        )
    note = example.get("note")
    if note is not None and (not isinstance(note, str) or not note.strip()):
        raise ValueError(
            f"feature {feature_id!r} in {module!r} has an invalid example note"
        )
    if output_marker(language) not in code:
        raise ValueError(
            f"feature {feature_id!r} in {module!r} must include an Output: comment"
        )
    return interface_id


def legacy_example(example, interface_ids):
    """Adapt the single-example catalog shape to the shared example model."""

    if not isinstance(example, dict) or set(example) != {"language", "code"}:
        return None
    interface_id = LEGACY_INTERFACES.get(example["language"], interface_ids[0])
    if interface_id not in interface_ids:
        interface_id = interface_ids[0]
    return {
        "interface": interface_id,
        "language": example["language"],
        "code": example["code"],
    }


class FeatureMatrixDirective(SphinxDirective):
    """Generate a module support table from ``_data/feature_matrix/<module>.json``."""

    required_arguments = 1
    optional_arguments = 0
    final_argument_whitespace = False
    has_content = False
    option_spec = {"class": directives.class_option}

    def run(self):
        module = self.arguments[0].strip()
        catalog_path = (
            Path(self.env.srcdir) / "_data" / "feature_matrix" / f"{module}.json"
        )
        self.env.note_dependency(str(catalog_path))
        try:
            spec = json.loads(catalog_path.read_text(encoding="utf-8"))
        except FileNotFoundError as error:
            raise self.error(f"feature matrix catalog is missing: {catalog_path}") from error
        except json.JSONDecodeError as error:
            raise self.error(f"feature matrix catalog is not valid JSON: {error}") from error

        interfaces = spec["interfaces"]
        features = spec["features"]
        interface_ids = [item["id"] for item in interfaces]
        if len(interface_ids) != len(set(interface_ids)):
            raise self.error(f"feature matrix {module!r} repeats an interface id")
        boundary_labels = spec.get("boundary_labels", {})
        if not isinstance(boundary_labels, dict):
            raise self.error(f"feature matrix {module!r} boundary labels must be an object")
        unknown_boundaries = set(boundary_labels) - set(interface_ids)
        if unknown_boundaries:
            raise self.error(
                f"feature matrix {module!r} has boundary labels for unknown interfaces: "
                f"{sorted(unknown_boundaries)}"
            )
        for interface_id, label in boundary_labels.items():
            if not isinstance(label, str) or not label.strip():
                raise self.error(
                    f"feature matrix {module!r} has an empty boundary label for "
                    f"interface {interface_id!r}"
                )
        boundary_note = spec.get("boundary_note", "")
        if not isinstance(boundary_note, str):
            raise self.error(f"feature matrix {module!r} boundary note must be a string")
        if boundary_labels and not boundary_note.strip():
            raise self.error(
                f"feature matrix {module!r} defines boundary labels without a boundary note"
            )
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
            anchor = feature.get("anchor")
            if anchor is not None and (
                not isinstance(anchor, str) or not anchor.strip()
            ):
                raise self.error(
                    f"feature {feature_id!r} in {module!r} has an invalid anchor"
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
            if "example" in feature and "examples" in feature:
                raise self.error(
                    f"feature {feature_id!r} in {module!r} defines both example and examples"
                )
            examples = feature.get("examples")
            if examples is not None:
                if not isinstance(examples, list) or not examples:
                    raise self.error(
                        f"feature {feature_id!r} in {module!r} has invalid examples"
                    )
                seen_examples = set()
                for example in examples:
                    interface_id = validate_example(
                        example, feature_id, module, interface_ids, support
                    )
                    if interface_id in seen_examples:
                        raise self.error(
                            f"feature {feature_id!r} in {module!r} repeats its "
                            f"{interface_id!r} example"
                        )
                    seen_examples.add(interface_id)
            elif "example" in feature:
                adapted = legacy_example(feature["example"], interface_ids)
                if adapted is None:
                    raise self.error(
                        f"feature {feature_id!r} in {module!r} has an invalid example"
                    )
                try:
                    validate_example(adapted, feature_id, module, interface_ids, support)
                except ValueError as error:
                    raise self.error(str(error)) from error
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
                status = feature["support"][interface_id]
                if status == "no" and interface_id in boundary_labels:
                    lines.append(f"        - {boundary_labels[interface_id]}")
                else:
                    lines.append(f"        - {STATUS_LABELS[status]}")
        lines.extend(
            [
                "",
                ".. note::",
                "   **Support key:** ✓ means the interface supports the complete workflow;",
                "   ◐ means it supports a restricted form, documented under that interface's",
                "   *Current limitations and differences*; — means no direct API, command, or",
                "   user-interface operation is available.",
                "",
            ]
        )
        if boundary_note:
            lines.extend([f"   {boundary_note}", ""])
        lines.extend(
            [
                ".. rubric:: Feature details",
                "",
                "Each ID from the table identifies one implementation workflow, its user-facing",
                "value, a canonical description, and minimal examples with their results as",
                "comments. When several interfaces expose the same workflow, the examples are",
                "grouped in tabs.",
            ]
        )

        for feature in features:
            anchor = feature.get("anchor")
            if anchor:
                detail_link = f"See :ref:`{feature['label']} <{anchor}>`."
            else:
                detail_link = f"See :doc:`{feature['label']} <{feature['doc']}>`."
            lines.extend(
                [
                    "",
                    f".. _{feature_anchor(feature['id'])}:",
                    "",
                    f".. rubric:: {feature['id']} — {feature['label']}",
                    "",
                    feature["description"],
                    "",
                    detail_link,
                ]
            )
            examples = feature.get("examples")
            if examples is None and "example" in feature:
                examples = [legacy_example(feature["example"], interface_ids)]
            if examples:
                examples = sorted(
                    examples, key=lambda example: interface_ids.index(example["interface"])
                )
                if len(examples) == 1:
                    example = examples[0]
                    if example.get("note"):
                        lines.extend(["", f".. note:: {example['note']}"])
                    lines.extend(["", f".. code-block:: {example['language']}", ""])
                    lines.extend(
                        f"   {line}" if line else "" for line in example["code"].splitlines()
                    )
                else:
                    lines.extend(["", ".. code-tabs::", ""])
                    for example in examples:
                        label = interfaces[interface_ids.index(example["interface"])]["label"]
                        lines.extend([
                            f"   .. code-tab:: {label}",
                            f"      :language: {example['language']}",
                        ])
                        if example.get("note"):
                            lines.append(f"      :note: {example['note']}")
                        lines.append("")
                        lines.extend(
                            f"      {line}" if line else ""
                            for line in example["code"].splitlines()
                        )
                        lines.append("")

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
