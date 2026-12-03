//! Safe, owned access to SNT3 DIPL projects and DIPH5 archives.

mod comparison;
mod format;
mod functions;
pub mod mat;
mod node;
mod project;
mod shared;

pub use comparison::{compare_diph5, Comparison, Difference, DifferenceKind};
pub use format::{format_dip_file, format_dip_source, FormatOptions};
pub use functions::{FunctionContext, FunctionNode, FunctionValue, ValueNodeData};
pub use node::{Node, NodeKind, Provenance, ValueType};
pub use project::Project;
pub use shared::{Error, Result};
