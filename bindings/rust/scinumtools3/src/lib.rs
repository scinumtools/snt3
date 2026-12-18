//! Safe native bindings organized as `puq`, `mat`, and `dip`, following C++.

mod comparison;
mod edit_session;
mod format;
mod functions;
pub mod dip;
pub mod mat;
pub mod puq;
mod node;
mod project;
mod shared;

pub use comparison::{compare_diph5, Comparison, Difference, DifferenceKind};
pub use format::{format_dip_file, format_dip_source, FormatOptions};
pub use functions::{FunctionContext, FunctionNode, FunctionValue, ValueNodeData};
pub use node::{Node, NodeKind, Provenance, ValueType};
pub use project::{ExportFormat, Project, ReportFormat, ReportOptions};
pub use shared::{Error, Result};
