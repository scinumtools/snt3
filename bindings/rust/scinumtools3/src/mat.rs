//! Typed material calculations backed by the native MAT facade.
//!
//! Results are represented by their canonical JSON record. This keeps the Rust
//! binding dependency-free while preserving every field returned by the C++
//! and REST APIs.

use crate::shared::{text, Error, Result};
use scinumtools3_sys as ffi;
use std::{
    ffi::{c_int, CStr},
    ptr::{self, NonNull},
};

/// Optional physical inputs for a MAT matter calculation.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct MatterInput {
    /// Reference-unit number density as a PUQ expression, such as `1.5e22*cm-3`.
    pub number_density: Option<String>,
    /// Material mass density as a PUQ expression, such as `1.02*g/cm3`.
    pub mass_density: Option<String>,
    /// Material volume as a PUQ expression, such as `1*L`.
    pub volume: Option<String>,
    /// Total material mass as a PUQ expression, such as `1*kg`.
    pub mass: Option<String>,
}

/// An owned MAT result record.
pub struct MatResult {
    raw: NonNull<ffi::snt_mat_result>,
}

impl Drop for MatResult {
    fn drop(&mut self) {
        unsafe { ffi::snt_mat_result_free(self.raw.as_ptr()) }
    }
}

impl MatResult {
    /// Return the canonical UTF-8 JSON record.
    pub fn json(&self) -> Result<String> {
        let mut required = 0;
        let mut error = ffi::snt_mat_error::default();
        check(
            unsafe {
                ffi::snt_mat_result_json(
                    self.raw.as_ptr(),
                    ptr::null_mut(),
                    0,
                    &mut required,
                    &mut error,
                )
            },
            &error,
        )?;
        if required == 0 {
            return Err(Error("C ABI returned a zero string size".into()));
        }
        let mut bytes = vec![0u8; required];
        let mut error = ffi::snt_mat_error::default();
        check(
            unsafe {
                ffi::snt_mat_result_json(
                    self.raw.as_ptr(),
                    bytes.as_mut_ptr().cast(),
                    bytes.len(),
                    &mut required,
                    &mut error,
                )
            },
            &error,
        )?;
        if bytes.pop() != Some(0) {
            return Err(Error("C ABI returned an unterminated string".into()));
        }
        String::from_utf8(bytes).map_err(|_| Error("C ABI returned invalid UTF-8".into()))
    }
}

fn check(status: c_int, error: &ffi::snt_mat_error) -> Result<()> {
    if status == 0 {
        return Ok(());
    }
    let message = if error.message.is_null() {
        format!("SNT3 MAT C ABI error {status}")
    } else {
        unsafe { CStr::from_ptr(error.message).to_string_lossy().into_owned() }
    };
    Err(Error(message))
}

fn optional_text(value: &Option<String>) -> Result<Option<std::ffi::CString>> {
    value.as_deref().map(text).transpose()
}

fn pointer(value: &Option<std::ffi::CString>) -> *const std::ffi::c_char {
    value.as_ref().map_or(ptr::null(), |value| value.as_ptr())
}

fn evaluate(
    expression: &str,
    natural: bool,
    matter: &MatterInput,
    call: impl FnOnce(
        *const std::ffi::c_char,
        c_int,
        *const std::ffi::c_char,
        *const std::ffi::c_char,
        *const std::ffi::c_char,
        *const std::ffi::c_char,
        *mut *mut ffi::snt_mat_result,
        *mut ffi::snt_mat_error,
    ) -> c_int,
) -> Result<MatResult> {
    let expression = text(expression)?;
    let number_density = optional_text(&matter.number_density)?;
    let mass_density = optional_text(&matter.mass_density)?;
    let volume = optional_text(&matter.volume)?;
    let mass = optional_text(&matter.mass)?;
    let mut raw = ptr::null_mut();
    let mut error = ffi::snt_mat_error::default();
    check(
        call(
            expression.as_ptr(),
            c_int::from(natural),
            pointer(&number_density),
            pointer(&mass_density),
            pointer(&volume),
            pointer(&mass),
            &mut raw,
            &mut error,
        ),
        &error,
    )?;
    Ok(MatResult {
        raw: NonNull::new(raw).ok_or_else(|| Error("C ABI returned a null MAT result".into()))?,
    })
}

/// Evaluate one element expression.
pub fn element(expression: &str) -> Result<MatResult> {
    element_with(expression, true, &MatterInput::default())
}

/// Evaluate one element expression with isotope and matter options.
pub fn element_with(expression: &str, natural: bool, matter: &MatterInput) -> Result<MatResult> {
    evaluate(expression, natural, matter, |e, n, nd, md, v, m, r, err| unsafe {
        ffi::snt_mat_element_eval(e, n, nd, md, v, m, r, err)
    })
}

/// Evaluate one chemical formula.
pub fn substance(expression: &str) -> Result<MatResult> {
    substance_with(expression, true, &MatterInput::default())
}

/// Evaluate one chemical formula with isotope and matter options.
pub fn substance_with(
    expression: &str,
    natural: bool,
    matter: &MatterInput,
) -> Result<MatResult> {
    evaluate(expression, natural, matter, |e, n, nd, md, v, m, r, err| unsafe {
        ffi::snt_mat_substance_eval(e, n, nd, md, v, m, r, err)
    })
}

/// Evaluate one material mixture with the default `number_fraction` normalization.
pub fn material(expression: &str) -> Result<MatResult> {
    material_with(expression, "number_fraction", true, &MatterInput::default())
}

/// Evaluate one material mixture with normalization, isotope, and matter options.
pub fn material_with(
    expression: &str,
    normalization: &str,
    natural: bool,
    matter: &MatterInput,
) -> Result<MatResult> {
    let expression = text(expression)?;
    let normalization = text(normalization)?;
    let number_density = optional_text(&matter.number_density)?;
    let mass_density = optional_text(&matter.mass_density)?;
    let volume = optional_text(&matter.volume)?;
    let mass = optional_text(&matter.mass)?;
    let mut raw = ptr::null_mut();
    let mut error = ffi::snt_mat_error::default();
    check(
        unsafe {
            ffi::snt_mat_material_eval(
                expression.as_ptr(),
                normalization.as_ptr(),
                c_int::from(natural),
                pointer(&number_density),
                pointer(&mass_density),
                pointer(&volume),
                pointer(&mass),
                &mut raw,
                &mut error,
            )
        },
        &error,
    )?;
    Ok(MatResult {
        raw: NonNull::new(raw).ok_or_else(|| Error("C ABI returned a null MAT result".into()))?,
    })
}
