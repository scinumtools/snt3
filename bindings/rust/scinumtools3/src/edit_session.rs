use crate::{
    comparison::read_comparison,
    shared::{check, path_text, read_string, text},
    Comparison, Error, Result,
};
use scinumtools3_sys as ffi;
use std::{
    ffi::{c_char, CStr},
    mem::MaybeUninit,
    path::Path,
    ptr::{self, NonNull},
};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
#[repr(i32)]
pub enum ValueEditPolicy {
    #[default]
    LiteralOnly = 0,
    ReplaceExpression = 1,
}
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum SourceLocationRole {
    Source,
    Declaration,
    Modification,
    Override,
    Definition,
    Registration,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct SourceRange {
    pub begin: usize,
    pub end: usize,
}
/// Source identity is name/path; durable source hashes are not exposed by this binding.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct InspectedSourceLocation {
    pub role: SourceLocationRole,
    pub source_name: String,
    pub source_path: String,
    pub line: usize,
    pub logical_source_name: String,
    pub logical_line: usize,
    pub modification_index: usize,
    pub embedded_registration: bool,
    pub source_text_available: bool,
}
/// Owned display snapshot. Only the issuing session and revision accept its ID.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ValueEditTarget {
    pub id: u64,
    pub path: String,
    pub document: String,
    pub range: SourceRange,
    pub value_text: String,
    pub literal: bool,
    pub unavailable_reason: String,
    pub location: InspectedSourceLocation,
}
impl ValueEditTarget {
    pub fn editable(&self) -> bool {
        self.unavailable_reason.is_empty()
    }
}
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum DiagnosticSeverity {
    Info,
    Warning,
    Error,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct SourceLocation {
    pub source: String,
    pub line: usize,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Diagnostic {
    pub severity: DiagnosticSeverity,
    pub code: String,
    pub message: String,
    pub details: String,
    pub suggestion: String,
    pub node_path: Option<String>,
    pub location: Option<SourceLocation>,
    pub origin: Option<SourceLocation>,
}
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PreviewResult {
    pub baseline_valid: bool,
    pub candidate_valid: bool,
    pub baseline_diagnostics: Vec<Diagnostic>,
    pub candidate_diagnostics: Vec<Diagnostic>,
    pub comparison: Comparison,
}

/// File-backed native editor. Drop releases the session; saves invalidate every target ID.
pub struct EditSession {
    raw: NonNull<ffi::snt_dip_edit_session>,
}
impl Drop for EditSession {
    fn drop(&mut self) {
        unsafe { ffi::snt_dip_edit_session_free(self.raw.as_ptr()) }
    }
}

// Only called with strings borrowed from live native snapshots.
unsafe fn string(value: *const c_char) -> String {
    if value.is_null() {
        String::new()
    } else {
        CStr::from_ptr(value).to_string_lossy().into_owned()
    }
}
impl EditSession {
    pub fn new(artifact: impl AsRef<Path>) -> Result<Self> {
        Self::with_options(artifact, false)
    }
    pub fn with_options(
        artifact: impl AsRef<Path>,
        allow_unset_setup_values: bool,
    ) -> Result<Self> {
        let artifact = path_text(artifact.as_ref())?;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_edit_session_create(
                    artifact.as_ptr(),
                    allow_unset_setup_values.into(),
                    &mut raw,
                    &mut error,
                )
            },
            error,
        )?;
        Ok(Self {
            raw: NonNull::new(raw)
                .ok_or_else(|| Error("C ABI returned a null edit session".into()))?,
        })
    }
    pub fn contains_document(&self, path: &str) -> Result<bool> {
        let path = text(path)?;
        let mut found = 0;
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_edit_session_contains_document(
                    self.raw.as_ptr(),
                    path.as_ptr(),
                    &mut found,
                    &mut error,
                )
            },
            error,
        )?;
        Ok(found != 0)
    }
    pub fn document_text(&self, path: &str) -> Result<String> {
        let path = text(path)?;
        read_string(|buffer, capacity, required, error| unsafe {
            ffi::snt_dip_edit_session_document_text(
                self.raw.as_ptr(),
                path.as_ptr(),
                buffer,
                capacity,
                required,
                error,
            )
        })
    }
    pub fn value_edit_targets(&mut self, path: &str) -> Result<Vec<ValueEditTarget>> {
        let path = text(path)?;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_edit_session_value_edit_targets(
                    self.raw.as_ptr(),
                    path.as_ptr(),
                    &mut raw,
                    &mut error,
                )
            },
            error,
        )?;
        struct Owned(*mut ffi::snt_dip_value_edit_targets);
        impl Drop for Owned {
            fn drop(&mut self) {
                unsafe { ffi::snt_dip_value_edit_targets_free(self.0) }
            }
        }
        let raw = Owned(raw);
        let mut result = Vec::new();
        for index in 0..unsafe { ffi::snt_dip_value_edit_targets_count(raw.0) } {
            let mut item = MaybeUninit::uninit();
            let mut error = ffi::snt_dip_error::default();
            check(
                unsafe {
                    ffi::snt_dip_value_edit_targets_get(raw.0, index, item.as_mut_ptr(), &mut error)
                },
                error,
            )?;
            let t = unsafe { item.assume_init() };
            let role = match t.role {
                0 => SourceLocationRole::Source,
                1 => SourceLocationRole::Declaration,
                2 => SourceLocationRole::Modification,
                3 => SourceLocationRole::Override,
                4 => SourceLocationRole::Definition,
                5 => SourceLocationRole::Registration,
                _ => return Err(Error("Unknown source location role".into())),
            };
            result.push(unsafe {
                ValueEditTarget {
                    id: t.id,
                    path: string(t.path),
                    document: string(t.document),
                    range: SourceRange {
                        begin: t.range_begin,
                        end: t.range_end,
                    },
                    value_text: string(t.value_text),
                    literal: t.literal != 0,
                    unavailable_reason: string(t.unavailable_reason),
                    location: InspectedSourceLocation {
                        role,
                        source_name: string(t.source_name),
                        source_path: string(t.source_path),
                        line: t.line,
                        logical_source_name: string(t.logical_source_name),
                        logical_line: t.logical_line,
                        modification_index: t.modification_index,
                        embedded_registration: t.embedded_registration != 0,
                        source_text_available: t.source_text_available != 0,
                    },
                }
            });
        }
        Ok(result)
    }
    pub fn preview_value(&self, target: u64, value: &str) -> Result<PreviewResult> {
        self.preview_value_with_policy(target, value, ValueEditPolicy::LiteralOnly)
    }
    pub fn preview_value_with_policy(
        &self,
        target: u64,
        value: &str,
        policy: ValueEditPolicy,
    ) -> Result<PreviewResult> {
        let value = text(value)?;
        let policy = policy as ffi::snt_dip_value_edit_policy;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_edit_session_preview_value(
                    self.raw.as_ptr(),
                    target,
                    value.as_ptr(),
                    &policy,
                    &mut raw,
                    &mut error,
                )
            },
            error,
        )?;
        struct Owned(*mut ffi::snt_dip_preview_result);
        impl Drop for Owned {
            fn drop(&mut self) {
                unsafe { ffi::snt_dip_preview_result_free(self.0) }
            }
        }
        let raw = Owned(raw);
        Ok(PreviewResult {
            baseline_valid: unsafe { ffi::snt_dip_preview_result_baseline_valid(raw.0) != 0 },
            candidate_valid: unsafe { ffi::snt_dip_preview_result_candidate_valid(raw.0) != 0 },
            baseline_diagnostics: unsafe { diagnostics(raw.0, 1)? },
            candidate_diagnostics: unsafe { diagnostics(raw.0, 0)? },
            comparison: unsafe { read_comparison(ffi::snt_dip_preview_result_comparison(raw.0))? },
        })
    }
    pub fn save_value(&mut self, target: u64, value: &str) -> Result<()> {
        self.save_value_with_policy(target, value, ValueEditPolicy::LiteralOnly)
    }
    pub fn save_value_with_policy(
        &mut self,
        target: u64,
        value: &str,
        policy: ValueEditPolicy,
    ) -> Result<()> {
        let value = text(value)?;
        let policy = policy as ffi::snt_dip_value_edit_policy;
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_edit_session_save_value(
                    self.raw.as_ptr(),
                    target,
                    value.as_ptr(),
                    &policy,
                    &mut error,
                )
            },
            error,
        )
    }
}

unsafe fn diagnostics(
    raw: *const ffi::snt_dip_preview_result,
    baseline: i32,
) -> Result<Vec<Diagnostic>> {
    let mut result = Vec::new();
    for index in 0..ffi::snt_dip_preview_result_diagnostic_count(raw, baseline) {
        let mut item = MaybeUninit::uninit();
        let mut error = ffi::snt_dip_error::default();
        check(
            ffi::snt_dip_preview_result_diagnostic_get(
                raw,
                baseline,
                index,
                item.as_mut_ptr(),
                &mut error,
            ),
            error,
        )?;
        let d = item.assume_init();
        let severity = match d.severity {
            0 => DiagnosticSeverity::Info,
            1 => DiagnosticSeverity::Warning,
            2 => DiagnosticSeverity::Error,
            _ => return Err(Error("Unknown diagnostic severity".into())),
        };
        result.push(Diagnostic {
            severity,
            code: string(d.code),
            message: string(d.message),
            details: string(d.details),
            suggestion: string(d.suggestion),
            node_path: (!d.node_path.is_null()).then(|| string(d.node_path)),
            location: (!d.location_source.is_null()).then(|| SourceLocation {
                source: string(d.location_source),
                line: d.location_line,
            }),
            origin: (!d.origin_source.is_null()).then(|| SourceLocation {
                source: string(d.origin_source),
                line: d.origin_line,
            }),
        });
    }
    Ok(result)
}
