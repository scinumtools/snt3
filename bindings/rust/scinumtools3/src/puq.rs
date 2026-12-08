//! Physical quantities backed by the native `snt::puq::Quantity` class.
use crate::shared::{check, read_string, text, Error, Result};
use scinumtools3_sys as ffi;
use std::ptr::{self, NonNull};

/// A built-in PUQ catalog available as plain text or JSON.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Catalog {
    UnitSystems,
    Prefixes,
    BaseUnits,
    DerivedUnits,
    Constants,
    Quantities,
    TemperatureUnits,
    LogarithmicUnits,
}

impl Catalog {
    fn raw(self) -> ffi::snt_puq_catalog {
        match self {
            Self::UnitSystems => ffi::SNT_PUQ_CATALOG_UNIT_SYSTEMS,
            Self::Prefixes => ffi::SNT_PUQ_CATALOG_PREFIXES,
            Self::BaseUnits => ffi::SNT_PUQ_CATALOG_BASE_UNITS,
            Self::DerivedUnits => ffi::SNT_PUQ_CATALOG_DERIVED_UNITS,
            Self::Constants => ffi::SNT_PUQ_CATALOG_CONSTANTS,
            Self::Quantities => ffi::SNT_PUQ_CATALOG_QUANTITIES,
            Self::TemperatureUnits => ffi::SNT_PUQ_CATALOG_TEMPERATURE_UNITS,
            Self::LogarithmicUnits => ffi::SNT_PUQ_CATALOG_LOGARITHMIC_UNITS,
        }
    }

    /// Render this catalog through the native formatter.
    pub fn text(self, json: bool) -> Result<String> {
        catalog(self, json)
    }
}

/// Read a built-in PUQ catalog, using the same native tables as the CLI and Python bindings.
pub fn catalog(catalog: Catalog, json: bool) -> Result<String> {
    read_string(|b, n, r, e| unsafe {
        ffi::snt_puq_catalog_text(catalog.raw(), json as ffi::snt_puq_catalog, b, n, r, e)
    })
}

/// An owned physical quantity. Conversion returns an independent quantity.
pub struct Quantity {
    pub(crate) raw: NonNull<ffi::snt_puq_quantity>,
}
impl Drop for Quantity {
    fn drop(&mut self) {
        unsafe { ffi::snt_puq_quantity_free(self.raw.as_ptr()) }
    }
}
impl Quantity {
    pub(crate) fn from_raw(raw: *mut ffi::snt_puq_quantity) -> Result<Self> {
        Ok(Self {
            raw: NonNull::new(raw).ok_or_else(|| Error("C ABI returned a null quantity".into()))?,
        })
    }
    /// Construct a native quantity from its string representation.
    pub fn new(expression: &str) -> Result<Self> {
        let expression = text(expression)?;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_puq_error::default();
        check(
            unsafe { ffi::snt_puq_quantity_create(expression.as_ptr(), &mut raw, &mut error) },
            error,
        )?;
        Self::from_raw(raw)
    }
    pub fn from_value(value: f64, units: &str) -> Result<Self> {
        let units = text(units)?;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_puq_error::default();
        check(
            unsafe {
                ffi::snt_puq_quantity_create_value(value, units.as_ptr(), &mut raw, &mut error)
            },
            error,
        )?;
        Self::from_raw(raw)
    }
    pub fn convert(&self, units: &str) -> Result<Self> {
        let units = text(units)?;
        let mut raw = ptr::null_mut();
        let mut error = ffi::snt_puq_error::default();
        check(
            unsafe {
                ffi::snt_puq_quantity_convert(
                    self.raw.as_ptr(),
                    units.as_ptr(),
                    &mut raw,
                    &mut error,
                )
            },
            error,
        )?;
        Self::from_raw(raw)
    }
    /// Format with the native quantity formatter. Errors use the usual Rust Result.
    pub fn to_string(&self) -> Result<String> {
        read_string(|b, n, r, e| unsafe {
            ffi::snt_puq_quantity_to_string(self.raw.as_ptr(), b, n, r, e)
        })
    }
    /// Scalar estimate in the quantity's current units.
    pub fn get_value(&self) -> Result<f64> {
        let mut value = 0.0;
        let mut error = ffi::snt_puq_error::default();
        check(
            unsafe { ffi::snt_puq_quantity_get_value(self.raw.as_ptr(), &mut value, &mut error) },
            error,
        )?;
        Ok(value)
    }
    /// Scalar absolute uncertainty in the quantity's current units.
    pub fn uncertainty(&self) -> Result<Option<f64>> {
        let mut present = 0;
        let mut error = ffi::snt_puq_error::default();
        check(
            unsafe {
                ffi::snt_puq_quantity_has_uncertainty(
                    self.raw.as_ptr(),
                    &mut present,
                    &mut error,
                )
            },
            error,
        )?;
        if present == 0 {
            return Ok(None);
        }
        let mut value = 0.0;
        check(
            unsafe {
                ffi::snt_puq_quantity_get_uncertainty(
                    self.raw.as_ptr(),
                    &mut value,
                    &mut error,
                )
            },
            error,
        )?;
        Ok(Some(value))
    }
}
