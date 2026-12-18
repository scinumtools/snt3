//! Raw declarations for the supported part of the SNT3 C ABI.
#![allow(non_camel_case_types)]

use std::ffi::{c_char, c_int, c_void};

#[repr(C)]
pub struct snt_dip_edit_session {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_dip_value_edit_targets {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_dip_preview_result {
    _private: [u8; 0],
}
pub type snt_dip_value_edit_policy = c_int;
pub const SNT_DIP_EDIT_LITERAL_ONLY: snt_dip_value_edit_policy = 0;
pub const SNT_DIP_EDIT_REPLACE_EXPRESSION: snt_dip_value_edit_policy = 1;

#[repr(C)]
pub struct snt_dip_value_edit_target {
    pub id: u64,
    pub path: *const c_char,
    pub document: *const c_char,
    pub range_begin: usize,
    pub range_end: usize,
    pub value_text: *const c_char,
    pub literal: c_int,
    pub unavailable_reason: *const c_char,
    pub role: c_int,
    pub source_name: *const c_char,
    pub source_path: *const c_char,
    pub line: usize,
    pub logical_source_name: *const c_char,
    pub logical_line: usize,
    pub modification_index: usize,
    pub embedded_registration: c_int,
    pub source_text_available: c_int,
}
#[repr(C)]
pub struct snt_dip_edit_diagnostic {
    pub severity: c_int,
    pub code: *const c_char,
    pub message: *const c_char,
    pub details: *const c_char,
    pub suggestion: *const c_char,
    pub node_path: *const c_char,
    pub location_source: *const c_char,
    pub location_line: usize,
    pub origin_source: *const c_char,
    pub origin_line: usize,
}
extern "C" {
    pub fn snt_dip_edit_session_create(
        artifact: *const c_char,
        allow_unset: c_int,
        result: *mut *mut snt_dip_edit_session,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_edit_session_free(session: *mut snt_dip_edit_session);
    pub fn snt_dip_edit_session_value_edit_targets(
        session: *mut snt_dip_edit_session,
        path: *const c_char,
        result: *mut *mut snt_dip_value_edit_targets,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_value_edit_targets_count(targets: *const snt_dip_value_edit_targets) -> usize;
    pub fn snt_dip_value_edit_targets_get(
        targets: *const snt_dip_value_edit_targets,
        index: usize,
        result: *mut snt_dip_value_edit_target,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_value_edit_targets_free(targets: *mut snt_dip_value_edit_targets);
    pub fn snt_dip_edit_session_document_text(
        session: *const snt_dip_edit_session,
        path: *const c_char,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_edit_session_contains_document(
        session: *const snt_dip_edit_session,
        path: *const c_char,
        result: *mut c_int,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_edit_session_preview_value(
        session: *const snt_dip_edit_session,
        target: u64,
        value: *const c_char,
        policy: *const snt_dip_value_edit_policy,
        result: *mut *mut snt_dip_preview_result,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_edit_session_save_value(
        session: *mut snt_dip_edit_session,
        target: u64,
        value: *const c_char,
        policy: *const snt_dip_value_edit_policy,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_preview_result_baseline_valid(result: *const snt_dip_preview_result) -> c_int;
    pub fn snt_dip_preview_result_candidate_valid(result: *const snt_dip_preview_result) -> c_int;
    pub fn snt_dip_preview_result_diagnostic_count(
        result: *const snt_dip_preview_result,
        baseline: c_int,
    ) -> usize;
    pub fn snt_dip_preview_result_diagnostic_get(
        result: *const snt_dip_preview_result,
        baseline: c_int,
        index: usize,
        diagnostic: *mut snt_dip_edit_diagnostic,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_preview_result_comparison(
        result: *const snt_dip_preview_result,
    ) -> *const snt_dip_comparison;
    pub fn snt_dip_preview_result_free(result: *mut snt_dip_preview_result);
}

#[repr(C)]
pub struct snt_dip_pattern_extractor {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_dip_pattern {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_dip_pattern_checker {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_dip_pattern_check_result {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_dip_pattern_difference {
    pub path: *const c_char,
    pub category: *const c_char,
    pub message: *const c_char,
}
extern "C" {
    pub fn snt_dip_parser_load_functions(
        dip: *mut snt_dip,
        module: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_checker_create(
        input: *const c_char,
        pattern: *const c_char,
        result: *mut *mut snt_dip_pattern_checker,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_checker_argument_max_differences(
        command: *mut snt_dip_pattern_checker,
        count: usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_checker_argument_options(
        command: *mut snt_dip_pattern_checker,
        options: *const snt_dip_pattern_options,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_checker_execute(
        command: *const snt_dip_pattern_checker,
        result: *mut *mut snt_dip_pattern_check_result,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_checker_free(command: *mut snt_dip_pattern_checker);
    pub fn snt_dip_pattern_check_result_matches(
        result: *const snt_dip_pattern_check_result,
    ) -> c_int;
    pub fn snt_dip_pattern_check_result_truncated(
        result: *const snt_dip_pattern_check_result,
    ) -> c_int;
    pub fn snt_dip_pattern_check_result_count(result: *const snt_dip_pattern_check_result)
        -> usize;
    pub fn snt_dip_pattern_check_result_to_json(
        result: *const snt_dip_pattern_check_result,
    ) -> *const c_char;
    pub fn snt_dip_pattern_check_result_get(
        result: *const snt_dip_pattern_check_result,
        index: usize,
        difference: *mut snt_dip_pattern_difference,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_check_result_free(result: *mut snt_dip_pattern_check_result);
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct snt_dip_pattern_options {
    pub include_dataset_values: c_int,
    pub include_attributes: c_int,
    pub include_attribute_values: c_int,
    pub include_dimensions: c_int,
    pub include_unlimited_dimensions: c_int,
    pub max_dataset_values: usize,
    pub max_attribute_values: usize,
    pub max_objects: usize,
    pub max_depth: usize,
    pub max_bytes: usize,
}
extern "C" {
    pub fn snt_dip_pattern_options_default(options: *mut snt_dip_pattern_options);
    pub fn snt_dip_pattern_extractor_create(
        input: *const c_char,
        result: *mut *mut snt_dip_pattern_extractor,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_extractor_argument_format(
        command: *mut snt_dip_pattern_extractor,
        format: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_extractor_argument_options(
        command: *mut snt_dip_pattern_extractor,
        options: *const snt_dip_pattern_options,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_extractor_formats(
        command: *const snt_dip_pattern_extractor,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_extractor_execute(
        command: *const snt_dip_pattern_extractor,
        result: *mut *mut snt_dip_pattern,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_pattern_extractor_free(command: *mut snt_dip_pattern_extractor);
    pub fn snt_dip_pattern_to_dipl(pattern: *const snt_dip_pattern) -> *const c_char;
    pub fn snt_dip_pattern_format(pattern: *const snt_dip_pattern) -> *const c_char;
    pub fn snt_dip_pattern_source(pattern: *const snt_dip_pattern) -> *const c_char;
    pub fn snt_dip_pattern_free(pattern: *mut snt_dip_pattern);
}

#[repr(C)]
pub struct snt_dip {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_dip_node {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_dip_function_context {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_dip_function_result {
    _private: [u8; 0],
}
pub type snt_dip_function_callback = Option<
    unsafe extern "C" fn(
        *const snt_dip_function_context,
        *mut snt_dip_function_result,
        *mut c_void,
    ) -> c_int,
>;
pub type snt_dip_function_destroy = Option<unsafe extern "C" fn(*mut c_void)>;
#[repr(C)]
pub struct snt_dip_comparison {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_mat_result {
    _private: [u8; 0],
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct snt_dip_error {
    pub code: c_int,
    pub message: *const c_char,
}
impl Default for snt_dip_error {
    fn default() -> Self {
        Self {
            code: 0,
            message: std::ptr::null(),
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct snt_dip_format_options {
    pub blank_lines_between_nodes: c_int,
    pub final_newline: c_int,
}

pub type snt_dip_export_format = c_int;
pub const SNT_DIP_EXPORT_CPP: snt_dip_export_format = 0;
pub const SNT_DIP_EXPORT_C: snt_dip_export_format = 1;
pub const SNT_DIP_EXPORT_FORTRAN: snt_dip_export_format = 2;
pub const SNT_DIP_EXPORT_RUST: snt_dip_export_format = 3;
pub const SNT_DIP_EXPORT_R: snt_dip_export_format = 4;
pub const SNT_DIP_EXPORT_JULIA: snt_dip_export_format = 5;
pub const SNT_DIP_EXPORT_JSON: snt_dip_export_format = 6;
pub const SNT_DIP_EXPORT_TOML: snt_dip_export_format = 7;
pub const SNT_DIP_EXPORT_YAML: snt_dip_export_format = 8;

pub type snt_dip_report_format = c_int;
pub const SNT_DIP_REPORT_TEX: snt_dip_report_format = 0;
pub const SNT_DIP_REPORT_PDF: snt_dip_report_format = 1;
pub const SNT_DIP_REPORT_MD: snt_dip_report_format = 2;
pub const SNT_DIP_REPORT_RST: snt_dip_report_format = 3;
pub const SNT_DIP_REPORT_HTML: snt_dip_report_format = 4;
pub const SNT_DIP_REPORT_TYP: snt_dip_report_format = 5;
pub const SNT_DIP_REPORT_TXT: snt_dip_report_format = 6;
pub const SNT_DIP_REPORT_JSON: snt_dip_report_format = 7;

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct snt_dip_report_options {
    pub input_label: *const c_char,
    pub intro_file: *const c_char,
    pub tex_compiler: *const c_char,
    pub title: *const c_char,
    pub author: *const c_char,
    pub date: *const c_char,
    pub version: *const c_char,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct snt_mat_error {
    pub code: c_int,
    pub message: *const c_char,
}
impl Default for snt_mat_error {
    fn default() -> Self {
        Self {
            code: 0,
            message: std::ptr::null(),
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct snt_dip_difference {
    pub path: *const c_char,
    pub category: *const c_char,
    pub kind: c_int,
    pub fields: *const c_char,
    pub before: *const c_char,
    pub after: *const c_char,
    pub changed_elements: usize,
    pub example_indices: *const usize,
    pub example_count: usize,
}
impl Default for snt_dip_difference {
    fn default() -> Self {
        unsafe { std::mem::zeroed() }
    }
}

extern "C" {
    pub fn snt_dip_node_is_array(
        node: *const snt_dip_node,
        result: *mut c_int,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_parser_add_function_value(
        dip: *mut snt_dip,
        name: *const c_char,
        callback: snt_dip_function_callback,
        user_data: *mut c_void,
        destroy: snt_dip_function_destroy,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_parser_add_function_nodes(
        dip: *mut snt_dip,
        name: *const c_char,
        callback: snt_dip_function_callback,
        user_data: *mut c_void,
        destroy: snt_dip_function_destroy,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_function_argument_count(context: *const snt_dip_function_context) -> usize;
    pub fn snt_dip_function_argument(
        context: *const snt_dip_function_context,
        index: usize,
        node: *mut *mut snt_dip_node,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_function_get_node(
        context: *const snt_dip_function_context,
        path: *const c_char,
        node: *mut *mut snt_dip_node,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_function_result_set_value(
        result: *mut snt_dip_function_result,
        value_type: c_int,
        values: *const c_void,
        count: usize,
        shape: *const usize,
        rank: usize,
        units: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_function_result_set_value_from_node(
        result: *mut snt_dip_function_result,
        node: *const snt_dip_node,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_function_result_add_node(
        result: *mut snt_dip_function_result,
        path: *const c_char,
        value_type: c_int,
        values: *const c_void,
        count: usize,
        shape: *const usize,
        rank: usize,
        units: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_function_result_add_node_from_node(
        result: *mut snt_dip_function_result,
        path: *const c_char,
        node: *const snt_dip_node,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_function_result_set_error(
        result: *mut snt_dip_function_result,
        message: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_has_value(
        node: *const snt_dip_node,
        result: *mut c_int,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_parser_create(out: *mut *mut snt_dip, error: *mut snt_dip_error) -> c_int;
    pub fn snt_dip_parser_free(dip: *mut snt_dip);
    pub fn snt_dip_parser_add_string(
        dip: *mut snt_dip,
        source: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_parser_add_file(
        dip: *mut snt_dip,
        path: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_parser_add_project(
        dip: *mut snt_dip,
        path: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_format_source(
        source: *const c_char,
        options: *const snt_dip_format_options,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_format_file(
        path: *const c_char,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_parser_add_schema_string(
        dip: *mut snt_dip,
        name: *const c_char,
        source: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_parser_add_override_string(
        dip: *mut snt_dip,
        source: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_parser_parse(dip: *mut snt_dip, error: *mut snt_dip_error) -> c_int;
    pub fn snt_dip_environment_load(
        dip: *mut snt_dip,
        path: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_environment_save(
        dip: *mut snt_dip,
        path: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_environment_get_source_count(
        dip: *const snt_dip,
        result: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_environment_get_source_path(
        dip: *const snt_dip,
        index: usize,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_environment_get_source_name(
        dip: *const snt_dip,
        index: usize,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_environment_generate(
        dip: *mut snt_dip,
        format: snt_dip_export_format,
        path: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_environment_generate_report_with_options(
        dip: *mut snt_dip,
        format: snt_dip_report_format,
        path: *const c_char,
        options: *const snt_dip_report_options,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_environment_get_node(
        dip: *const snt_dip,
        path: *const c_char,
        out: *mut *mut snt_dip_node,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_free(node: *mut snt_dip_node);
    pub fn snt_dip_node_get_size(
        node: *const snt_dip_node,
        out: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_kind(
        node: *const snt_dip_node,
        out: *mut c_int,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_path(
        node: *const snt_dip_node,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_entry(
        node: *const snt_dip_node,
        index: usize,
        name: *mut c_char,
        capacity: usize,
        required: *mut usize,
        out: *mut *mut snt_dip_node,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_type(
        node: *const snt_dip_node,
        out: *mut c_int,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_shape(
        node: *const snt_dip_node,
        dimensions: *mut usize,
        capacity: usize,
        rank: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_value_size(
        node: *const snt_dip_node,
        out: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_copy_bool_array(
        node: *const snt_dip_node,
        values: *mut c_int,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_copy_int64_array(
        node: *const snt_dip_node,
        values: *mut i64,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_copy_uint64_array(
        node: *const snt_dip_node,
        values: *mut u64,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_copy_double_array(
        node: *const snt_dip_node,
        values: *mut f64,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_copy_string_array(
        node: *const snt_dip_node,
        offsets: *mut usize,
        offsets_capacity: usize,
        bytes: *mut c_char,
        bytes_capacity: usize,
        count: *mut usize,
        bytes_required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_bool(
        node: *const snt_dip_node,
        out: *mut c_int,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_int64(
        node: *const snt_dip_node,
        out: *mut i64,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_uint64(
        node: *const snt_dip_node,
        out: *mut u64,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_double(
        node: *const snt_dip_node,
        out: *mut f64,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_string(
        node: *const snt_dip_node,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_has_units(
        node: *const snt_dip_node,
        out: *mut c_int,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_units(
        node: *const snt_dip_node,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_provenance(
        node: *const snt_dip_node,
        source_name: *mut c_char,
        source_name_capacity: usize,
        source_name_required: *mut usize,
        source_line: *mut usize,
        source_code: *mut c_char,
        source_code_capacity: usize,
        source_code_required: *mut usize,
        override_source_name: *mut c_char,
        override_source_name_capacity: usize,
        override_source_name_required: *mut usize,
        override_line: *mut usize,
        override_code: *mut c_char,
        override_code_capacity: usize,
        override_code_required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_is_overridden(
        node: *const snt_dip_node,
        out: *mut c_int,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_has_metadata(
        node: *const snt_dip_node,
        name: *const c_char,
        out: *mut c_int,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_node_get_metadata(
        node: *const snt_dip_node,
        name: *const c_char,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_compare_files(
        before: *const c_char,
        after: *const c_char,
        scope: c_int,
        max_examples: usize,
        out: *mut *mut snt_dip_comparison,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_comparison_free(result: *mut snt_dip_comparison);
    pub fn snt_dip_comparison_summary(
        result: *const snt_dip_comparison,
        added: *mut usize,
        removed: *mut usize,
        changed: *mut usize,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_comparison_count(result: *const snt_dip_comparison) -> usize;
    pub fn snt_dip_comparison_get(
        result: *const snt_dip_comparison,
        index: usize,
        out: *mut snt_dip_difference,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_mat_element_eval(
        expression: *const c_char,
        natural: c_int,
        number_density: *const c_char,
        mass_density: *const c_char,
        volume: *const c_char,
        mass: *const c_char,
        result: *mut *mut snt_mat_result,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_eval(
        expression: *const c_char,
        natural: c_int,
        number_density: *const c_char,
        mass_density: *const c_char,
        volume: *const c_char,
        mass: *const c_char,
        result: *mut *mut snt_mat_result,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_eval(
        expression: *const c_char,
        normalization: *const c_char,
        natural: c_int,
        number_density: *const c_char,
        mass_density: *const c_char,
        volume: *const c_char,
        mass: *const c_char,
        result: *mut *mut snt_mat_result,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_result_json(
        result: *const snt_mat_result,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_result_free(result: *mut snt_mat_result);
}

#[repr(C)]
pub struct snt_puq_quantity {
    _private: [u8; 0],
}
pub type snt_puq_catalog = c_int;
pub const SNT_PUQ_CATALOG_UNIT_SYSTEMS: snt_puq_catalog = 0;
pub const SNT_PUQ_CATALOG_PREFIXES: snt_puq_catalog = 1;
pub const SNT_PUQ_CATALOG_BASE_UNITS: snt_puq_catalog = 2;
pub const SNT_PUQ_CATALOG_DERIVED_UNITS: snt_puq_catalog = 3;
pub const SNT_PUQ_CATALOG_CONSTANTS: snt_puq_catalog = 4;
pub const SNT_PUQ_CATALOG_QUANTITIES: snt_puq_catalog = 5;
pub const SNT_PUQ_CATALOG_TEMPERATURE_UNITS: snt_puq_catalog = 6;
pub const SNT_PUQ_CATALOG_LOGARITHMIC_UNITS: snt_puq_catalog = 7;
#[repr(C)]
#[derive(Clone, Copy)]
pub struct snt_puq_error {
    pub code: c_int,
    pub message: *const c_char,
}
impl Default for snt_puq_error {
    fn default() -> Self {
        Self {
            code: 0,
            message: std::ptr::null(),
        }
    }
}
#[repr(C)]
pub struct snt_mat_element {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_mat_substance {
    _private: [u8; 0],
}
#[repr(C)]
pub struct snt_mat_material {
    _private: [u8; 0],
}
#[repr(C)]
#[derive(Default)]
pub struct snt_mat_matter_spec {
    pub number_density: *const snt_puq_quantity,
    pub mass_density: *const snt_puq_quantity,
    pub volume: *const snt_puq_quantity,
    pub mass: *const snt_puq_quantity,
}

extern "C" {
    pub fn snt_puq_quantity_create(
        expression: *const c_char,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_quantity_create_value(
        value: f64,
        units: *const c_char,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_quantity_to_string(
        quantity: *const snt_puq_quantity,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_quantity_get_value(
        quantity: *const snt_puq_quantity,
        result: *mut f64,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_quantity_has_uncertainty(
        quantity: *const snt_puq_quantity,
        result: *mut c_int,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_quantity_get_uncertainty(
        quantity: *const snt_puq_quantity,
        result: *mut f64,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_catalog_text(
        catalog: snt_puq_catalog,
        json: c_int,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_quantity_eval(
        expression: *const c_char,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_quantity_convert(
        quantity: *const snt_puq_quantity,
        units: *const c_char,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_quantity_format(
        quantity: *const snt_puq_quantity,
        buffer: *mut c_char,
        capacity: usize,
        error: *mut snt_puq_error,
    ) -> c_int;
    pub fn snt_puq_quantity_free(quantity: *mut snt_puq_quantity);
    pub fn snt_mat_element_create(
        expression: *const c_char,
        result: *mut *mut snt_mat_element,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_free(object: *mut snt_mat_element);
    pub fn snt_mat_element_to_string(
        object: *const snt_mat_element,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_set_matter(
        object: *mut snt_mat_element,
        inputs: *const snt_mat_matter_spec,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_get_mass(
        object: *const snt_mat_element,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_get_mass_density(
        object: *const snt_mat_element,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_get_number_density(
        object: *const snt_mat_element,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_get_total_number_density(
        object: *const snt_mat_element,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_get_volume(
        object: *const snt_mat_element,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_get_component_mass(
        object: *const snt_mat_element,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_protons(
        object: *const snt_mat_element,
        result: *mut f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_neutrons(
        object: *const snt_mat_element,
        result: *mut f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_element_electrons(
        object: *const snt_mat_element,
        result: *mut f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_create(
        expression: *const c_char,
        result: *mut *mut snt_mat_substance,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_free(object: *mut snt_mat_substance);
    pub fn snt_mat_substance_to_string(
        object: *const snt_mat_substance,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_set_matter(
        object: *mut snt_mat_substance,
        inputs: *const snt_mat_matter_spec,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_get_mass(
        object: *const snt_mat_substance,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_get_mass_density(
        object: *const snt_mat_substance,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_get_number_density(
        object: *const snt_mat_substance,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_get_total_number_density(
        object: *const snt_mat_substance,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_get_volume(
        object: *const snt_mat_substance,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_get_component_mass(
        object: *const snt_mat_substance,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_get_composite_mass(
        object: *const snt_mat_substance,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_protons(
        object: *const snt_mat_substance,
        result: *mut f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_neutrons(
        object: *const snt_mat_substance,
        result: *mut f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_electrons(
        object: *const snt_mat_substance,
        result: *mut f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_create(
        expression: *const c_char,
        result: *mut *mut snt_mat_material,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_free(object: *mut snt_mat_material);
    pub fn snt_mat_material_to_string(
        object: *const snt_mat_material,
        buffer: *mut c_char,
        capacity: usize,
        required: *mut usize,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_set_matter(
        object: *mut snt_mat_material,
        inputs: *const snt_mat_matter_spec,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_get_mass(
        object: *const snt_mat_material,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_get_mass_density(
        object: *const snt_mat_material,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_get_number_density(
        object: *const snt_mat_material,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_get_total_number_density(
        object: *const snt_mat_material,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_get_volume(
        object: *const snt_mat_material,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_get_composite_mass(
        object: *const snt_mat_material,
        result: *mut *mut snt_puq_quantity,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_protons(
        object: *const snt_mat_material,
        result: *mut f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_neutrons(
        object: *const snt_mat_material,
        result: *mut f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_electrons(
        object: *const snt_mat_material,
        result: *mut f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_substance_add(
        object: *mut snt_mat_substance,
        expression: *const c_char,
        proportion: c_int,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_add(
        object: *mut snt_mat_material,
        expression: *const c_char,
        proportion: f64,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_mat_material_create_with_norm(
        expression: *const c_char,
        normalization: c_int,
        result: *mut *mut snt_mat_material,
        error: *mut snt_mat_error,
    ) -> c_int;
    pub fn snt_dip_parser_add_source(
        dip: *mut snt_dip,
        name: *const c_char,
        path: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
    pub fn snt_dip_parser_add_unit(
        dip: *mut snt_dip,
        name: *const c_char,
        expression: *const c_char,
        error: *mut snt_dip_error,
    ) -> c_int;
}
