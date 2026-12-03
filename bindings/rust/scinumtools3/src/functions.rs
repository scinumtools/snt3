use crate::{
    shared::{check, text},
    Error, Node, Result,
};
use scinumtools3_sys as ffi;
use std::{
    ffi::{c_int, c_void, CString},
    marker::PhantomData,
    panic::{catch_unwind, AssertUnwindSafe},
    ptr::{self, NonNull},
};

/// A callback's already-evaluated environment. It cannot outlive the invocation.
pub struct FunctionContext<'a> {
    raw: *const ffi::snt_dip_function_context,
    _scope: PhantomData<&'a ()>,
}

impl FunctionContext<'_> {
    /// Snapshot one already-evaluated local value, including units and metadata.
    pub fn node(&self, path: &str) -> Result<Node<'_>> {
        let path = text(path)?;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_function_get_node(self.raw, path.as_ptr(), &mut raw, &mut error)
            },
            error,
        )?;
        Ok(Node {
            raw: NonNull::new(raw)
                .ok_or_else(|| Error("C ABI returned a null callback node".into()))?,
            _project: PhantomData,
        })
    }
    fn arguments(&self) -> Result<Vec<Node<'_>>> {
        let count = unsafe { ffi::snt_dip_function_argument_count(self.raw) };
        (0..count)
            .map(|index| {
                let mut raw = ptr::null_mut();
                let mut error = ffi::snt_dip_error::default();
                check(
                    unsafe {
                        ffi::snt_dip_function_argument(self.raw, index, &mut raw, &mut error)
                    },
                    error,
                )?;
                Ok(Node {
                    raw: NonNull::new(raw)
                        .ok_or_else(|| Error("C ABI returned a null argument".into()))?,
                    _project: PhantomData,
                })
            })
            .collect()
    }
}

/// Owned primitive callback result data. Arrays are flattened; shape is stored separately.
#[derive(Debug, Clone, PartialEq)]
pub enum FunctionValue {
    Bool(Vec<bool>),
    Int(Vec<i64>),
    UInt(Vec<u64>),
    Float(Vec<f64>),
    String(Vec<String>),
}

/// A callback's computed value and optional units, converted by the target declaration.
#[derive(Debug, Clone, PartialEq)]
pub struct ValueNodeData {
    pub value: FunctionValue,
    /// Empty for a scalar, or the dimensions of a flattened array.
    pub shape: Vec<usize>,
    pub units: Option<String>,
}

impl ValueNodeData {
    pub fn with_units(mut self, units: impl Into<String>) -> Self {
        self.units = Some(units.into());
        self
    }
    /// The native builder checks that the dimension product matches the value count.
    pub fn with_shape(mut self, shape: impl Into<Vec<usize>>) -> Self {
        self.shape = shape.into();
        self
    }
    /// Copy primitive value data from a node. Use native result helpers through the sys
    /// crate when exact float128 storage or metadata on generated nodes is required.
    pub fn from_node(node: &Node<'_>) -> Result<Self> {
        let kind = node.value_type()?.0;
        if !node.has_value()? {
            return Err(Error(
                "cannot return an absent value as primitive callback data".into(),
            ));
        }
        let value = match kind {
            1 => FunctionValue::Bool(node.as_bool_array()?),
            2 => FunctionValue::String(node.as_string_array()?),
            4 | 128 | 256 | 512 | 32768 => FunctionValue::UInt(node.as_u64_array()?),
            8 | 16 | 32 | 16384 => FunctionValue::Int(node.as_i64_array()?),
            1024 | 2048 => FunctionValue::Float(node.as_f64_array()?),
            _ => return Err(Error("unsupported primitive callback result type".into())),
        };
        Ok(Self {
            value,
            shape: if node.is_array()? {
                node.shape()?
            } else {
                Vec::new()
            },
            units: node.units()?,
        })
    }
    fn write(&self, result: *mut ffi::snt_dip_function_result, path: Option<&str>) -> Result<()> {
        let path = path.map(text).transpose()?;
        let units = self.units.as_deref().map(text).transpose()?;
        let mut error = ffi::snt_dip_error::default();
        let mut write = |kind, values: *const c_void, count| {
            let units = units.as_ref().map_or(ptr::null(), |s| s.as_ptr());
            let status = unsafe {
                if let Some(path) = &path {
                    ffi::snt_dip_function_result_add_node(
                        result,
                        path.as_ptr(),
                        kind,
                        values,
                        count,
                        self.shape.as_ptr(),
                        self.shape.len(),
                        units,
                        &mut error,
                    )
                } else {
                    ffi::snt_dip_function_result_set_value(
                        result,
                        kind,
                        values,
                        count,
                        self.shape.as_ptr(),
                        self.shape.len(),
                        units,
                        &mut error,
                    )
                }
            };
            check(status, error)
        };
        match &self.value {
            FunctionValue::Bool(values) => {
                let values: Vec<c_int> = values.iter().map(|&v| c_int::from(v)).collect();
                write(1, values.as_ptr().cast(), values.len())
            }
            FunctionValue::Int(values) => write(32, values.as_ptr().cast(), values.len()),
            FunctionValue::UInt(values) => write(512, values.as_ptr().cast(), values.len()),
            FunctionValue::Float(values) => write(2048, values.as_ptr().cast(), values.len()),
            FunctionValue::String(values) => {
                let strings: Vec<_> = values.iter().map(|s| text(s)).collect::<Result<_>>()?;
                let pointers: Vec<_> = strings.iter().map(|s| s.as_ptr()).collect();
                write(2, pointers.as_ptr().cast(), pointers.len())
            }
        }
    }
}

macro_rules! value_from {
    ($type:ty, $variant:ident) => {
        impl From<$type> for ValueNodeData {
            fn from(value: $type) -> Self {
                Self {
                    value: FunctionValue::$variant(vec![value]),
                    shape: vec![],
                    units: None,
                }
            }
        }
        impl From<Vec<$type>> for ValueNodeData {
            fn from(values: Vec<$type>) -> Self {
                let count = values.len();
                Self {
                    value: FunctionValue::$variant(values),
                    shape: vec![count],
                    units: None,
                }
            }
        }
    };
}
value_from!(bool, Bool);
value_from!(i64, Int);
value_from!(u64, UInt);
value_from!(f64, Float);
value_from!(String, String);
impl From<&str> for ValueNodeData {
    fn from(value: &str) -> Self {
        Self::from(value.to_owned())
    }
}

/// A named node returned by a node-producing function.
#[derive(Debug, Clone, PartialEq)]
pub struct FunctionNode {
    pub path: String,
    pub data: ValueNodeData,
}
impl FunctionNode {
    pub fn new(path: impl Into<String>, data: impl Into<ValueNodeData>) -> Self {
        Self {
            path: path.into(),
            data: data.into(),
        }
    }
}

trait CallbackResult {
    fn write(&self, result: *mut ffi::snt_dip_function_result) -> Result<()>;
}
impl CallbackResult for ValueNodeData {
    fn write(&self, result: *mut ffi::snt_dip_function_result) -> Result<()> {
        self.write(result, None)
    }
}
impl CallbackResult for Vec<FunctionNode> {
    fn write(&self, result: *mut ffi::snt_dip_function_result) -> Result<()> {
        for node in self {
            node.data.write(result, Some(&node.path))?;
        }
        Ok(())
    }
}

unsafe extern "C" fn invoke<F, R>(
    context: *const ffi::snt_dip_function_context,
    result: *mut ffi::snt_dip_function_result,
    data: *mut c_void,
) -> c_int
where
    F: Fn(&FunctionContext<'_>, &[Node<'_>]) -> Result<R>,
    R: CallbackResult,
{
    let outcome = catch_unwind(AssertUnwindSafe(|| {
        let context = FunctionContext {
            raw: context,
            _scope: PhantomData,
        };
        let arguments = context.arguments()?;
        let callback = unsafe { &*data.cast::<F>() };
        callback(&context, &arguments)?.write(result)
    }));
    let message = match outcome {
        Ok(Ok(())) => return 0,
        Ok(Err(error)) => error.0,
        Err(payload) => format!(
            "Rust callback panicked: {}",
            payload
                .downcast_ref::<&str>()
                .copied()
                .or_else(|| payload.downcast_ref::<String>().map(String::as_str))
                .unwrap_or("unknown panic")
        ),
    };
    // Error text is copied by the native result before this CString is dropped.
    let message = CString::new(message.replace('\0', "\\0")).expect("NUL bytes were replaced");
    unsafe { ffi::snt_dip_function_result_set_error(result, message.as_ptr(), ptr::null_mut()) };
    1
}

unsafe extern "C" fn destroy<F>(data: *mut c_void) {
    // A user-defined capture destructor must also never unwind across C.
    let _ = catch_unwind(AssertUnwindSafe(|| unsafe {
        drop(Box::from_raw(data.cast::<F>()))
    }));
}

fn register<F, R>(project: *mut ffi::snt_dip, name: &str, callback: F, nodes: bool) -> Result<()>
where
    F: Fn(&FunctionContext<'_>, &[Node<'_>]) -> Result<R> + 'static,
    R: CallbackResult,
{
    let name = text(name)?;
    let data = Box::into_raw(Box::new(callback));
    let mut error = ffi::snt_dip_error::default();
    let status = unsafe {
        if nodes {
            ffi::snt_dip_parser_add_function_nodes(
                project,
                name.as_ptr(),
                Some(invoke::<F, R>),
                data.cast(),
                Some(destroy::<F>),
                &mut error,
            )
        } else {
            ffi::snt_dip_parser_add_function_value(
                project,
                name.as_ptr(),
                Some(invoke::<F, R>),
                data.cast(),
                Some(destroy::<F>),
                &mut error,
            )
        }
    };
    // Copy the thread-local native error before dropping captures, which could call C.
    let outcome = check(status, error);
    if outcome.is_err() {
        unsafe { destroy::<F>(data.cast()) };
    }
    outcome
}

pub(crate) fn register_value<F>(project: *mut ffi::snt_dip, name: &str, callback: F) -> Result<()>
where
    F: Fn(&FunctionContext<'_>, &[Node<'_>]) -> Result<ValueNodeData> + 'static,
{
    register(project, name, callback, false)
}
pub(crate) fn register_nodes<F>(project: *mut ffi::snt_dip, name: &str, callback: F) -> Result<()>
where
    F: Fn(&FunctionContext<'_>, &[Node<'_>]) -> Result<Vec<FunctionNode>> + 'static,
{
    register(project, name, callback, true)
}
