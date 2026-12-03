//! Native `Element`, `Substance`, and `Material` objects with typed quantities.
//!
//! Compatibility evaluation functions also expose canonical JSON records.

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
    evaluate(
        expression,
        natural,
        matter,
        |e, n, nd, md, v, m, r, err| unsafe {
            ffi::snt_mat_element_eval(e, n, nd, md, v, m, r, err)
        },
    )
}

/// Evaluate one chemical formula.
pub fn substance(expression: &str) -> Result<MatResult> {
    substance_with(expression, true, &MatterInput::default())
}

/// Evaluate one chemical formula with isotope and matter options.
pub fn substance_with(expression: &str, natural: bool, matter: &MatterInput) -> Result<MatResult> {
    evaluate(
        expression,
        natural,
        matter,
        |e, n, nd, md, v, m, r, err| unsafe {
            ffi::snt_mat_substance_eval(e, n, nd, md, v, m, r, err)
        },
    )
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

/// Typed optional matter constraints shared with the native MAT objects.
#[derive(Default)]
pub struct MatterSpec {
    pub number_density: Option<crate::puq::Quantity>,
    pub mass_density: Option<crate::puq::Quantity>,
    pub volume: Option<crate::puq::Quantity>,
    pub mass: Option<crate::puq::Quantity>,
}
impl MatterSpec {
    fn native(&self) -> ffi::snt_mat_matter_spec {
        let raw = |q: &Option<crate::puq::Quantity>| {
            q.as_ref()
                .map_or(ptr::null(), |q| q.raw.as_ptr().cast_const())
        };
        ffi::snt_mat_matter_spec {
            number_density: raw(&self.number_density),
            mass_density: raw(&self.mass_density),
            volume: raw(&self.volume),
            mass: raw(&self.mass),
        }
    }
}

/// Component normalization modes, with the same meaning as snt::mat::Norm.
#[repr(i32)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Norm {
    Number = 0,
    NumberFraction = 1,
    MassFraction = 2,
}

macro_rules! mat_object {
    ($name:ident, $raw:ty, $create:path, $free:path, $format:path, $set:path,
     optional { $($optional:ident => $optional_ffi:path),* },
     quantity { $($quantity:ident => $quantity_ffi:path),* },
     scalar { $($scalar:ident => $scalar_ffi:path),* }) => {
        /// An owned instance of the corresponding native C++ MAT class.
        pub struct $name { raw: NonNull<$raw> }
        impl Drop for $name { fn drop(&mut self) { unsafe { $free(self.raw.as_ptr()) } } }
        impl $name {
            pub fn new(expression: &str) -> Result<Self> {
                let expression = text(expression)?;
                let mut raw = ptr::null_mut();
                let mut error = ffi::snt_mat_error::default();
                check(unsafe { $create(expression.as_ptr(), &mut raw, &mut error) }, &error)?;
                Ok(Self { raw: NonNull::new(raw).ok_or_else(|| Error("C ABI returned a null MAT object".into()))? })
            }
            pub fn to_string(&self) -> Result<String> {
                crate::shared::read_string(|b,n,r,e| unsafe { $format(self.raw.as_ptr(), b,n,r,e) })
            }
            /// Replace the matter constraints. Native validation commits only consistent inputs.
            pub fn set_matter(&mut self, inputs: &MatterSpec) -> Result<()> {
                let mut error = ffi::snt_mat_error::default();
                check(unsafe { $set(self.raw.as_ptr(), &inputs.native(), &mut error) }, &error)
            }
            $(pub fn $optional(&self) -> Result<Option<crate::puq::Quantity>> {
                let mut raw = ptr::null_mut();
                let mut error = ffi::snt_mat_error::default();
                check(unsafe { $optional_ffi(self.raw.as_ptr(), &mut raw, &mut error) }, &error)?;
                if raw.is_null() { Ok(None) } else { crate::puq::Quantity::from_raw(raw).map(Some) }
            })*
            $(pub fn $quantity(&self) -> Result<crate::puq::Quantity> {
                let mut raw = ptr::null_mut();
                let mut error = ffi::snt_mat_error::default();
                check(unsafe { $quantity_ffi(self.raw.as_ptr(), &mut raw, &mut error) }, &error)?;
                crate::puq::Quantity::from_raw(raw)
            })*
            $(pub fn $scalar(&self) -> Result<f64> {
                let mut value = 0.0;
                let mut error = ffi::snt_mat_error::default();
                check(unsafe { $scalar_ffi(self.raw.as_ptr(), &mut value, &mut error) }, &error)?;
                Ok(value)
            })*
        }
    };
}

mat_object!(Element, ffi::snt_mat_element, ffi::snt_mat_element_create, ffi::snt_mat_element_free, ffi::snt_mat_element_to_string, ffi::snt_mat_element_set_matter,
    optional { get_mass => ffi::snt_mat_element_get_mass, get_mass_density => ffi::snt_mat_element_get_mass_density, get_number_density => ffi::snt_mat_element_get_number_density, get_total_number_density => ffi::snt_mat_element_get_total_number_density, get_volume => ffi::snt_mat_element_get_volume },
    quantity { get_component_mass => ffi::snt_mat_element_get_component_mass },
    scalar { protons => ffi::snt_mat_element_protons, neutrons => ffi::snt_mat_element_neutrons, electrons => ffi::snt_mat_element_electrons }
);

mat_object!(Substance, ffi::snt_mat_substance, ffi::snt_mat_substance_create, ffi::snt_mat_substance_free, ffi::snt_mat_substance_to_string, ffi::snt_mat_substance_set_matter,
    optional { get_mass => ffi::snt_mat_substance_get_mass, get_mass_density => ffi::snt_mat_substance_get_mass_density, get_number_density => ffi::snt_mat_substance_get_number_density, get_total_number_density => ffi::snt_mat_substance_get_total_number_density, get_volume => ffi::snt_mat_substance_get_volume },
    quantity { get_component_mass => ffi::snt_mat_substance_get_component_mass, get_composite_mass => ffi::snt_mat_substance_get_composite_mass },
    scalar { protons => ffi::snt_mat_substance_protons, neutrons => ffi::snt_mat_substance_neutrons, electrons => ffi::snt_mat_substance_electrons }
);

mat_object!(Material, ffi::snt_mat_material, ffi::snt_mat_material_create, ffi::snt_mat_material_free, ffi::snt_mat_material_to_string, ffi::snt_mat_material_set_matter,
    optional { get_mass => ffi::snt_mat_material_get_mass, get_mass_density => ffi::snt_mat_material_get_mass_density, get_number_density => ffi::snt_mat_material_get_number_density, get_total_number_density => ffi::snt_mat_material_get_total_number_density, get_volume => ffi::snt_mat_material_get_volume },
    quantity { get_composite_mass => ffi::snt_mat_material_get_composite_mass },
    scalar { protons => ffi::snt_mat_material_protons, neutrons => ffi::snt_mat_material_neutrons, electrons => ffi::snt_mat_material_electrons }
);

impl Substance {
    pub fn add(&mut self, expression: &str, proportion: i32) -> Result<()> {
        let expression = text(expression)?;
        let mut error = ffi::snt_mat_error::default();
        check(
            unsafe {
                ffi::snt_mat_substance_add(
                    self.raw.as_ptr(),
                    expression.as_ptr(),
                    proportion,
                    &mut error,
                )
            },
            &error,
        )
    }
}

impl Material {
    pub fn add(&mut self, expression: &str, proportion: f64) -> Result<()> {
        let expression = text(expression)?;
        let mut error = ffi::snt_mat_error::default();
        check(
            unsafe {
                ffi::snt_mat_material_add(
                    self.raw.as_ptr(),
                    expression.as_ptr(),
                    proportion,
                    &mut error,
                )
            },
            &error,
        )
    }
}

impl Material {
    pub fn with_norm(expression: &str, normalization: Norm) -> Result<Self> {
        let expression = text(expression)?;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_mat_error::default();
        check(
            unsafe {
                ffi::snt_mat_material_create_with_norm(
                    expression.as_ptr(),
                    normalization as i32,
                    &mut raw,
                    &mut error,
                )
            },
            &error,
        )?;
        Ok(Self {
            raw: NonNull::new(raw).ok_or_else(|| Error("C ABI returned a null material".into()))?,
        })
    }
}
