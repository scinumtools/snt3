//! Scientific file patterns. Uses the native HDF5/NetCDF-4 readers without a Rust file backend.
use crate::shared::{check, path_text, read_string, text};
use crate::{Error, Result};
use scinumtools3_sys as ffi;
use std::{
    ffi::CStr,
    path::{Path, PathBuf},
    ptr::{self, NonNull},
};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Options {
    pub include_dataset_values: bool,
    pub include_attributes: bool,
    pub include_attribute_values: bool,
    pub include_dimensions: bool,
    pub include_unlimited_dimensions: bool,
    pub max_dataset_values: usize,
    pub max_attribute_values: usize,
    pub max_objects: usize,
    pub max_depth: usize,
    pub max_bytes: usize,
}
impl Default for Options {
    fn default() -> Self {
        let mut value = std::mem::MaybeUninit::<ffi::snt_dip_pattern_options>::uninit();
        unsafe {
            ffi::snt_dip_pattern_options_default(value.as_mut_ptr());
        }
        let value = unsafe { value.assume_init() };
        Self {
            include_dataset_values: value.include_dataset_values != 0,
            include_attributes: value.include_attributes != 0,
            include_attribute_values: value.include_attribute_values != 0,
            include_dimensions: value.include_dimensions != 0,
            include_unlimited_dimensions: value.include_unlimited_dimensions != 0,
            max_dataset_values: value.max_dataset_values,
            max_attribute_values: value.max_attribute_values,
            max_objects: value.max_objects,
            max_depth: value.max_depth,
            max_bytes: value.max_bytes,
        }
    }
}

pub struct Extractor {
    raw: NonNull<ffi::snt_dip_pattern_extractor>,
}
impl Drop for Extractor {
    fn drop(&mut self) {
        unsafe { ffi::snt_dip_pattern_extractor_free(self.raw.as_ptr()) }
    }
}
impl Extractor {
    /// Configure an input; opening and reading are deferred to execute().
    pub fn new(input: impl AsRef<Path>) -> Result<Self> {
        let input = path_text(input.as_ref())?;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe { ffi::snt_dip_pattern_extractor_create(input.as_ptr(), &mut raw, &mut error) },
            error,
        )?;
        Ok(Self {
            raw: NonNull::new(raw).ok_or_else(|| Error("Native extractor is null".into()))?,
        })
    }
    pub fn argument_format(&mut self, format: &str) -> Result<()> {
        let format = text(format)?;
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_pattern_extractor_argument_format(
                    self.raw.as_ptr(),
                    format.as_ptr(),
                    &mut error,
                )
            },
            error,
        )
    }
    pub fn argument_options(&mut self, value: Options) -> Result<()> {
        let options = ffi::snt_dip_pattern_options {
            include_dataset_values: value.include_dataset_values.into(),
            include_attributes: value.include_attributes.into(),
            include_attribute_values: value.include_attribute_values.into(),
            include_dimensions: value.include_dimensions.into(),
            include_unlimited_dimensions: value.include_unlimited_dimensions.into(),
            max_dataset_values: value.max_dataset_values,
            max_attribute_values: value.max_attribute_values,
            max_objects: value.max_objects,
            max_depth: value.max_depth,
            max_bytes: value.max_bytes,
        };
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_pattern_extractor_argument_options(
                    self.raw.as_ptr(),
                    &options,
                    &mut error,
                )
            },
            error,
        )
    }
    pub fn formats(&self) -> Result<Vec<String>> {
        let formats = read_string(|buffer, capacity, required, error| unsafe {
            ffi::snt_dip_pattern_extractor_formats(
                self.raw.as_ptr(),
                buffer,
                capacity,
                required,
                error,
            )
        })?;
        Ok(formats.lines().map(str::to_owned).collect())
    }
    pub fn execute(&self) -> Result<Pattern> {
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_pattern_extractor_execute(self.raw.as_ptr(), &mut raw, &mut error)
            },
            error,
        )?;
        Ok(Pattern {
            raw: NonNull::new(raw).ok_or_else(|| Error("Native pattern is null".into()))?,
        })
    }
}

/// An owned extraction result. Strings remain available after its extractor is dropped.
pub struct Pattern {
    raw: NonNull<ffi::snt_dip_pattern>,
}
impl Drop for Pattern {
    fn drop(&mut self) {
        unsafe { ffi::snt_dip_pattern_free(self.raw.as_ptr()) }
    }
}
impl Pattern {
    pub fn to_dipl(&self) -> String {
        unsafe { CStr::from_ptr(ffi::snt_dip_pattern_to_dipl(self.raw.as_ptr())) }
            .to_string_lossy()
            .into_owned()
    }
    pub fn format(&self) -> String {
        unsafe { CStr::from_ptr(ffi::snt_dip_pattern_format(self.raw.as_ptr())) }
            .to_string_lossy()
            .into_owned()
    }
    pub fn source(&self) -> PathBuf {
        PathBuf::from(
            unsafe { CStr::from_ptr(ffi::snt_dip_pattern_source(self.raw.as_ptr())) }
                .to_string_lossy()
                .into_owned(),
        )
    }
}

/// Configure a read-only scientific-file check against a saved DIPL pattern.
pub struct Checker {
    raw: NonNull<ffi::snt_dip_pattern_checker>,
}
impl Drop for Checker {
    fn drop(&mut self) {
        unsafe { ffi::snt_dip_pattern_checker_free(self.raw.as_ptr()) }
    }
}
impl Checker {
    pub fn new(input: impl AsRef<Path>, pattern: impl AsRef<Path>) -> Result<Self> {
        let input = path_text(input.as_ref())?;
        let pattern = path_text(pattern.as_ref())?;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_pattern_checker_create(
                    input.as_ptr(),
                    pattern.as_ptr(),
                    &mut raw,
                    &mut error,
                )
            },
            error,
        )?;
        Ok(Self {
            raw: NonNull::new(raw).ok_or_else(|| Error("Native checker is null".into()))?,
        })
    }
    pub fn argument_max_differences(&mut self, count: usize) -> Result<()> {
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_pattern_checker_argument_max_differences(
                    self.raw.as_ptr(),
                    count,
                    &mut error,
                )
            },
            error,
        )
    }
    pub fn argument_options(&mut self, value: Options) -> Result<()> {
        let options = ffi::snt_dip_pattern_options {
            include_dataset_values: value.include_dataset_values.into(),
            include_attributes: value.include_attributes.into(),
            include_attribute_values: value.include_attribute_values.into(),
            include_dimensions: value.include_dimensions.into(),
            include_unlimited_dimensions: value.include_unlimited_dimensions.into(),
            max_dataset_values: value.max_dataset_values,
            max_attribute_values: value.max_attribute_values,
            max_objects: value.max_objects,
            max_depth: value.max_depth,
            max_bytes: value.max_bytes,
        };
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_pattern_checker_argument_options(
                    self.raw.as_ptr(),
                    &options,
                    &mut error,
                )
            },
            error,
        )
    }
    pub fn execute(&self) -> Result<CheckResult> {
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_dip_error::default();
        check(
            unsafe {
                ffi::snt_dip_pattern_checker_execute(self.raw.as_ptr(), &mut raw, &mut error)
            },
            error,
        )?;
        Ok(CheckResult {
            raw: NonNull::new(raw).ok_or_else(|| Error("Native check result is null".into()))?,
        })
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Difference {
    pub path: String,
    pub category: String,
    pub message: String,
}
/// An independent, owned result; mismatches are data rather than operation errors.
pub struct CheckResult {
    raw: NonNull<ffi::snt_dip_pattern_check_result>,
}
impl Drop for CheckResult {
    fn drop(&mut self) {
        unsafe { ffi::snt_dip_pattern_check_result_free(self.raw.as_ptr()) }
    }
}
impl CheckResult {
    pub fn matches(&self) -> bool {
        unsafe { ffi::snt_dip_pattern_check_result_matches(self.raw.as_ptr()) != 0 }
    }
    pub fn truncated(&self) -> bool {
        unsafe { ffi::snt_dip_pattern_check_result_truncated(self.raw.as_ptr()) != 0 }
    }
    pub fn to_json(&self) -> String {
        unsafe { CStr::from_ptr(ffi::snt_dip_pattern_check_result_to_json(self.raw.as_ptr())) }
            .to_string_lossy()
            .into_owned()
    }
    pub fn differences(&self) -> Result<Vec<Difference>> {
        let count = unsafe { ffi::snt_dip_pattern_check_result_count(self.raw.as_ptr()) };
        let mut result = Vec::with_capacity(count);
        for index in 0..count {
            let mut value = ffi::snt_dip_pattern_difference {
                path: ptr::null(),
                category: ptr::null(),
                message: ptr::null(),
            };
            let mut error = ffi::snt_dip_error::default();
            check(
                unsafe {
                    ffi::snt_dip_pattern_check_result_get(
                        self.raw.as_ptr(),
                        index,
                        &mut value,
                        &mut error,
                    )
                },
                error,
            )?;
            result.push(Difference {
                path: unsafe { CStr::from_ptr(value.path) }
                    .to_string_lossy()
                    .into_owned(),
                category: unsafe { CStr::from_ptr(value.category) }
                    .to_string_lossy()
                    .into_owned(),
                message: unsafe { CStr::from_ptr(value.message) }
                    .to_string_lossy()
                    .into_owned(),
            });
        }
        Ok(result)
    }
}
