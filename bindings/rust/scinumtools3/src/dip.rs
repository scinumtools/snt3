//! DIPL parser, evaluated environment, cursors, and value nodes.
pub mod pattern;
pub use crate::edit_session::{
    Diagnostic, DiagnosticSeverity, EditSession, InspectedSourceLocation, PreviewResult,
    SourceLocation, SourceLocationRole, SourceRange, ValueEditPolicy, ValueEditTarget,
};
use crate::{
    shared::{check, path_text, text},
    Result,
};
pub use crate::project::{ExportFormat, Project, ReportFormat, ReportOptions};
use scinumtools3_sys as ffi;
use std::{ops::Deref, path::Path};

pub use crate::comparison::{compare_diph5, Comparison, Difference, DifferenceKind};
pub use crate::format::{format_dip_file, format_dip_source, FormatOptions};
pub use crate::functions::{FunctionContext, FunctionNode, FunctionValue, ValueNodeData};
pub use crate::node::{NodeKind, Provenance, ValueType};

/// A read-only native value node, including its type, units, and metadata.
pub use crate::node::ValueNode;

/// Parser and registrations. Parsing transfers ownership into an Environment.
pub struct DIP {
    project: Project,
}

/// An evaluated DIPL model. Nodes and cursors borrow this environment.
pub struct Environment {
    project: Project,
}

impl DIP {
    pub fn new() -> Result<Self> {
        Project::new().map(|project| Self { project })
    }
    pub fn load(path: impl AsRef<Path>) -> Result<Environment> {
        Environment::load(path)
    }
    /// One-shot source/project load with explicitly selected native function modules.
    pub fn load_with_functions(path: impl AsRef<Path>, functions: &[&str]) -> Result<Environment> {
        Project::load_with_functions(path, functions).map(|project| Environment { project })
    }
    pub fn add_string(&mut self, source: &str) -> Result<()> {
        self.project.add_source(source)
    }
    /// Explicitly load an optional native function module, such as "materials".
    pub fn load_functions(&mut self, module: &str) -> Result<()> {
        self.project.load_functions(module)
    }
    pub fn add_file(&mut self, path: impl AsRef<Path>) -> Result<()> {
        self.project.add_file(path)
    }
    pub fn add_project(&mut self, path: impl AsRef<Path>) -> Result<()> {
        self.project.add_project(path)
    }
    pub fn add_schema_string(&mut self, name: &str, source: &str) -> Result<()> {
        self.project.add_schema(name, source)
    }
    pub fn add_override_string(&mut self, source: &str) -> Result<()> {
        self.project.add_override(source)
    }
    pub fn add_source(&mut self, name: &str, path: impl AsRef<Path>) -> Result<()> {
        let name = text(name)?;
        let path = path_text(path.as_ref())?;
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_parser_add_source(
                    self.project.raw.as_ptr(),
                    name.as_ptr(),
                    path.as_ptr(),
                    &mut error,
                )
            },
            error,
        )
    }
    pub fn add_unit(&mut self, name: &str, expression: &str) -> Result<()> {
        let name = text(name)?;
        let expression = text(expression)?;
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_parser_add_unit(
                    self.project.raw.as_ptr(),
                    name.as_ptr(),
                    expression.as_ptr(),
                    &mut error,
                )
            },
            error,
        )
    }
    pub fn add_function_value<F>(&mut self, name: &str, callback: F) -> Result<()>
    where
        F: Fn(&FunctionContext<'_>, &[ValueNode<'_>]) -> Result<ValueNodeData> + 'static,
    {
        self.project.add_function_value(name, callback)
    }
    pub fn add_function_nodes<F>(&mut self, name: &str, callback: F) -> Result<()>
    where
        F: Fn(&FunctionContext<'_>, &[ValueNode<'_>]) -> Result<Vec<FunctionNode>> + 'static,
    {
        self.project.add_function_nodes(name, callback)
    }
    /// Consume the parser, evaluate it once, and return the owning environment.
    pub fn parse(mut self) -> Result<Environment> {
        self.project.parse()?;
        Ok(Environment {
            project: self.project,
        })
    }
}

impl Environment {
    pub fn load(path: impl AsRef<Path>) -> Result<Self> {
        Project::load(path).map(|project| Self { project })
    }
    pub fn save(&self, path: impl AsRef<Path>) -> Result<()> {
        self.project.save(path)
    }
    /// Export evaluated parameters using the native generator.
    pub fn generate(&self, format: ExportFormat, path: impl AsRef<Path>) -> Result<()> {
        self.project.generate(format, path)
    }
    /// Generate a report with default cover settings.
    pub fn generate_report(&self, format: ReportFormat, path: impl AsRef<Path>) -> Result<()> {
        self.project.generate_report(format, path)
    }
    /// Generate a report with explicit cover and compiler settings.
    pub fn generate_report_with_options(
        &self,
        format: ReportFormat,
        path: impl AsRef<Path>,
        options: &ReportOptions,
    ) -> Result<()> {
        self.project.generate_report_with_options(format, path, options)
    }
    pub fn get_node(&self, path: &str) -> Result<ValueNode<'_>> {
        let node = self.project.node(path)?;
        node.value_type()?;
        Ok(node)
    }
    /// Rust's fallible counterpart to C++ environment[path].
    pub fn cursor(&self, path: &str) -> Result<Cursor<'_>> {
        Ok(Cursor {
            environment: self,
            node: self.project.node(path)?,
        })
    }
    pub fn source_files(&self) -> Result<Vec<std::path::PathBuf>> {
        self.project.source_files()
    }
}

/// A path into an evaluated environment, with typed value conversion.
pub struct Cursor<'a> {
    environment: &'a Environment,
    node: ValueNode<'a>,
}
impl<'a> Deref for Cursor<'a> {
    type Target = ValueNode<'a>;
    fn deref(&self) -> &Self::Target {
        &self.node
    }
}
impl Cursor<'_> {
    pub fn get_node(&self) -> Result<ValueNode<'_>> {
        self.environment.get_node(&self.node.path()?)
    }
    pub fn as_value<T: FromValueNode>(&self) -> Result<T> {
        T::from_value_node(&self.node)
    }
}

/// Supported scalar and array conversions, delegated to the native typed getters.
pub trait FromValueNode: Sized {
    fn from_value_node(node: &ValueNode<'_>) -> Result<Self>;
}
macro_rules! conversion {
    ($($kind:ty => $method:ident),+) => { $(impl FromValueNode for $kind {
        fn from_value_node(node: &ValueNode<'_>) -> Result<Self> { node.$method() }
    })+ };
}
conversion!(bool => as_bool, i64 => as_i64, u64 => as_u64, f64 => as_f64, String => as_string,
    Vec<bool> => as_bool_array, Vec<i64> => as_i64_array, Vec<u64> => as_u64_array,
    Vec<f64> => as_f64_array, Vec<String> => as_string_array);
