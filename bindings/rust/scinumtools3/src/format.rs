use crate::shared::{path_text, read_string, text, Result};
use scinumtools3_sys as ffi;
use std::path::Path;

/// Style settings for DIPL source formatting.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FormatOptions {
    /// Blank lines between sibling node blocks.
    pub blank_lines_between_nodes: u8,
    /// Whether formatted output ends with one newline.
    pub final_newline: bool,
}

impl Default for FormatOptions {
    fn default() -> Self {
        Self {
            blank_lines_between_nodes: 1,
            final_newline: true,
        }
    }
}

/// Format DIPL source text without evaluating values or changing node order.
pub fn format_dip_source(source: &str, options: FormatOptions) -> Result<String> {
    let source = text(source)?;
    let options = ffi::snt_dip_format_options {
        blank_lines_between_nodes: options.blank_lines_between_nodes.into(),
        final_newline: if options.final_newline { 1 } else { 0 },
    };
    read_string(|buffer, capacity, required, error| unsafe {
        ffi::snt_dip_format_source(source.as_ptr(), &options, buffer, capacity, required, error)
    })
}

/// Format one DIPL source file using the nearest DIPfile's format settings.
pub fn format_dip_file(path: impl AsRef<Path>) -> Result<String> {
    let path = path_text(path.as_ref())?;
    read_string(|buffer, capacity, required, error| unsafe {
        ffi::snt_dip_format_file(path.as_ptr(), buffer, capacity, required, error)
    })
}
