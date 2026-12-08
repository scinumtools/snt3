"""DIPL formatting, validation, and lint helpers matching ``snt::dip::tools``."""

from . import (
    FormatOptions,
    LintOptions,
    LintResult,
    ValidationOptions,
    ValidationResult,
    format_source,
    lint_environment,
    lint_file,
    lint_text,
    validate_file,
    validate_text,
)

# The native C++ entry point is ``snt::dip::tools::format``.
format = format_source

__all__ = [
    "FormatOptions",
    "LintOptions",
    "LintResult",
    "ValidationOptions",
    "ValidationResult",
    "format",
    "format_source",
    "lint_environment",
    "lint_file",
    "lint_text",
    "validate_file",
    "validate_text",
]
