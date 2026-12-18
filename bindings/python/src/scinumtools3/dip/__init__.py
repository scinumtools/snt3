from .._snt import dip as _dip
from . import pattern

Environment = _dip.Environment
Cursor = _dip.Cursor
CursorEntry = _dip.CursorEntry
DIP = _dip.DIP
ValueNode = _dip.ValueNode
ValueNodeData = _dip.ValueNodeData
PathKind = _dip.PathKind
ExportFormat = _dip.ExportFormat
ReportFormat = getattr(_dip, "ReportFormat", None)
Adapter = _dip.Adapter
AdapterContext = _dip.AdapterContext
OutputPlan = _dip.OutputPlan
OutputMapping = _dip.OutputMapping
resolve_output_plan = _dip.resolve_output_plan
ExistingOutputPolicy = _dip.ExistingOutputPolicy
run_adapter = _dip.run_adapter
run_adapter_project = _dip.run_adapter_project
run_adapter_snapshot = _dip.run_adapter_snapshot
ComparisonScope = _dip.ComparisonScope
DifferenceKind = _dip.DifferenceKind
ComparisonOptions = _dip.ComparisonOptions
Difference = _dip.Difference
ComparisonResult = _dip.ComparisonResult
compare = _dip.compare
compare_diph5 = _dip.compare_diph5
render_comparison = _dip.render_comparison

PybindException = _dip.PybindException

ArtifactKind = _dip.ArtifactKind
ValueChangeKind = _dip.ValueChangeKind
ValueChange = _dip.ValueChange
ValueInspection = _dip.ValueInspection
InspectionCapabilities = _dip.InspectionCapabilities
CompositionKind = _dip.CompositionKind
OperationType = _dip.OperationType
CompositionNode = _dip.CompositionNode
CompositionGraph = _dip.CompositionGraph
DependencyEventKind = _dip.DependencyEventKind
DependencyEdge = _dip.DependencyEdge
DependencyEvent = _dip.DependencyEvent
DependencyGraph = _dip.DependencyGraph
TableColumnInspection = _dip.TableColumnInspection
TableInspection = _dip.TableInspection
RecordFilter = _dip.RecordFilter
RecordQuery = _dip.RecordQuery
RecordField = _dip.RecordField
RecordItem = _dip.RecordItem
RecordResult = _dip.RecordResult
RecordFormat = _dip.RecordFormat
SourceLocation = _dip.SourceLocation
DiagnosticSeverity = _dip.DiagnosticSeverity
Diagnostic = _dip.Diagnostic
FormatOptions = _dip.FormatOptions
ValidationOptions = _dip.ValidationOptions
ValidationResult = _dip.ValidationResult
LintOptions = _dip.LintOptions
LintResult = _dip.LintResult

detect_artifact = _dip.detect_artifact
open_artifact = _dip.open_artifact
reload_artifact = _dip.reload_artifact
inspect_value = _dip.inspect_value
inspect_values = _dip.inspect_values
inspect_capabilities = _dip.inspect_capabilities
inspect_dependency_graph = _dip.inspect_dependency_graph
inspect_table = _dip.inspect_table
inspect_tables = _dip.inspect_tables
records = _dip.records
records_text = _dip.records_text
format_source = _dip.format_source
validate_text = _dip.validate_text
validate_file = _dip.validate_file
lint_text = _dip.lint_text
lint_file = _dip.lint_file
lint_environment = _dip.lint_environment
read_value_slice = _dip.read_value_slice
SemanticDescription = _dip.SemanticDescription
OverrideTargetKind = _dip.OverrideTargetKind
OverrideContract = _dip.OverrideContract
SemanticList = _dip.SemanticList
SchemaMemberInspection = _dip.SchemaMemberInspection
MetadataConstraintInspection = _dip.MetadataConstraintInspection
SchemaDefinitionInspection = _dip.SchemaDefinitionInspection
SchemaApplicationInspection = _dip.SchemaApplicationInspection
SchemaValueAssociation = _dip.SchemaValueAssociation
SchemaHierarchyInspection = _dip.SchemaHierarchyInspection
PreviewOverrideKind = _dip.PreviewOverrideKind
PreviewOverride = _dip.PreviewOverride
PreviewResult = _dip.PreviewResult
EditSession = _dip.EditSession
ValueEditPolicy = _dip.ValueEditPolicy
ValueEditTarget = _dip.ValueEditTarget
SourceRange = _dip.SourceRange
SourceLocationRole = _dip.SourceLocationRole
InspectedSourceLocation = _dip.InspectedSourceLocation
describe = _dip.describe
override_contract = _dip.override_contract
list_descriptions = _dip.list_descriptions
schema_hierarchy = _dip.schema_hierarchy
preview = _dip.preview

from . import inspect, tools


def diagnostic_from_exception(error):
    """Return the structured diagnostic attached to a DIP exception, if any."""
    return getattr(error, "diagnostic", None)
