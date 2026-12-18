export interface SourceLocation { source: string; line: number }
export interface Diagnostic {
  code: string;
  message: string;
  details: string;
  suggestion: string;
  path: string | null;
  location: SourceLocation | null;
}
export interface Validation { valid: boolean; diagnostic: Diagnostic | null }
export interface Metadata {
  description: string;
  category: string;
  visibility: string;
  rationale: string;
  recommendedRange: string;
  scientificImpact: string;
  performanceImpact: string;
  deprecated: string;
  replacement: string;
  since: string;
  native: string[];
  requires: string[];
  conflicts: string[];
  implies: string[];
  see: string[];
  example: string[];
}
export interface Description {
  path: string;
  kind: string;
  declaredType: string;
  storedType: string;
  shape: number[];
  elements: number;
  valueText: string | null;
  valueUnavailableReason: string;
  units: string | null;
  metadata: Metadata;
  tags: string[];
  overridden: boolean;
  options: string[];
  optionLabels: string[];
  condition: string | null;
  declaration: SourceLocation | null;
  overrideLocation: SourceLocation | null;
  dependenciesRecorded: boolean;
  dependencies: { target: string; request: string }[];
}
export interface SchemaMember {
  name: string;
  relativePath: string;
  kind: string;
  type: string | null;
  units: string | null;
  schemaRefs: string[];
  options: string[];
  optionLabels: string[];
  condition: string | null;
  metadata: Metadata;
  origin: SourceLocation | null;
  dimensions: { min: number; max: number | null }[];
  members: SchemaMember[];
}
export interface SchemaHierarchy {
  schema: "snt-schema-hierarchy/1";
  definitionsAvailable: boolean;
  applicationsComplete: boolean;
  definitions: { id: string; name: string; metadata: Metadata;
    origin: SourceLocation | null; members: SchemaMember[] }[];
  applications: { path: string; kind: string; schemaIds: string[];
    inheritedFromCollection: boolean | null; origin: SourceLocation | null }[];
  values: { path: string; appliedSchemaIds: string[];
    contributingSchemaId: string | null }[];
}
/** Text-backed registrations. `name` is the unit/schema name or code source identity. */
export interface NamedText { name: string; text: string }
/** In-memory equivalent of DIPfile registration phases; code and overrides retain order. */
export interface ProjectInput {
  units?: NamedText[];
  schemas?: NamedText[];
  code: NamedText[];
  overrides?: NamedText[];
}
/** Static text bundle produced by `snt dip package`. No network access occurs during evaluation. */
export interface ProjectBundle {
  format: "snt-dipl-project-bundle/1";
  entry: string;
  files: { path: string; text: string }[];
}
export const ValueEditPolicy: { readonly LiteralOnly: "LiteralOnly"; readonly ReplaceExpression: "ReplaceExpression" };
export type ValueEditPolicy = "LiteralOnly" | "ReplaceExpression";
export interface ValueEditTarget {
  /** Decimal uint64 string: never convert to Number. */
  id: string;
  path: string;
  document: string;
  range: { begin: number; end: number };
  valueText: string;
  literal: boolean;
  unavailableReason: string;
  editable: boolean;
  location: {
    /** 0=source, 1=declaration, 2=modification, 3=override, 4=definition, 5=registration. */
    role: number;
    source: { name: string; path: string };
    line: number;
    logicalSourceName: string;
    logicalLine: number;
    modificationIndex: number;
    embeddedRegistration: boolean;
    sourceTextAvailable: boolean;
  };
}
export interface EditDiagnostic extends Diagnostic {
  /** 0=info, 1=warning, 2=error. */
  severity: number;
  origin: SourceLocation | null;
}
export interface EditPreviewResult {
  baselineValid: boolean;
  candidateValid: boolean;
  baselineDiagnostics: EditDiagnostic[];
  candidateDiagnostics: EditDiagnostic[];
  comparison: {
    added: number; removed: number; changed: number;
    differences: { path: string; category: string; kind: number; fields: string[];
      before: string; after: string; changedElements: number; exampleIndices: number[] }[];
  };
}
export interface EditSessionOptions { allowUnsetSetupValues?: boolean }
export class EditSession {
  private constructor();
  containsDocument(path: string): boolean;
  documentText(path: string): string;
  valueEditTargets(path: string): ValueEditTarget[];
  previewValue(id: string, value: string, policy?: ValueEditPolicy): EditPreviewResult;
  /** Save into the private virtual filesystem, then obtain source with exportBundle(). */
  saveValue(id: string, value: string, policy?: ValueEditPolicy): void;
  exportBundle(): ProjectBundle;
  dispose(): void;
}
export class DIPLModel {
  paths(): string[];
  describe(path: string, maxValueElements?: number): Description;
  describeMany(paths: string[], maxValueElements?: number): Description[];
  schemas(): SchemaHierarchy;
  /** Reevaluate the original source with this replacement override body. */
  withOverride(body: string): DIPLModel;
  dispose(): void;
}
export interface DIPLLoadOptions extends Record<string, unknown> {
  /** Optional native function modules; none are loaded by default. */
  functions?: string[];
}
export function loadDIPL(options?: DIPLLoadOptions): Promise<{
  editSession(input: string | ProjectBundle, options?: EditSessionOptions): EditSession;
  parse(source: string): DIPLModel;
  parseProject(project: ProjectInput): DIPLModel;
  parseBundle(bundle: ProjectBundle): DIPLModel;
  validate(source: string, overrideBody?: string): Validation;
  validateProject(project: ProjectInput, overrideBody?: string): Validation;
  validateBundle(bundle: ProjectBundle, overrideBody?: string): Validation;
}>;
export interface PUQConversionOptions {
  inputSystem?: string;
  outputSystem?: string;
  outputQuantity?: string;
}
export function loadPUQ(options?: Record<string, unknown>): Promise<{
  systems(): string[];
  convert(expression: string, outputUnits: string, options?: PUQConversionOptions): string;
}>;
export interface MATQuantity { value: number; units: string; text: string }
export interface MATComponent {
  expression: string;
  proportion: number;
  count: number;
  mass: MATQuantity;
  protons: number;
  neutrons: number;
  electrons: number;
  number_fraction: number;
  mass_fraction: number;
  ion_mass_approximation: boolean;
  ion_mass_correction: boolean;
}
export interface MATCompositeRow {
  expression: string;
  count: number;
  mass: MATQuantity;
  protons: number;
  neutrons: number;
  electrons: number;
  number_fraction: number;
  mass_fraction: number;
  ion_mass_approximation: boolean;
  ion_mass_correction: boolean;
}
export interface MATComposite {
  components: MATCompositeRow[];
  sum: MATCompositeRow;
  avg: MATCompositeRow;
}
export interface MATMatterRow {
  expression: string;
  number_density: MATQuantity | null;
  mass_density: MATQuantity | null;
  count: MATQuantity | null;
  mass: MATQuantity | null;
}
export interface MATMatter {
  volume: MATQuantity | null;
  mass: MATQuantity | null;
  mass_density: MATQuantity | null;
  number_density: MATQuantity | null;
  total_number_density: MATQuantity | null;
  components: MATMatterRow[];
  sum: MATMatterRow;
  avg: MATMatterRow;
}
export interface MATElement {
  expression: string;
  element: string;
  declared_isotope: number;
  effective_isotope_number: number;
  charge: number;
  mass: MATQuantity;
  protons: number;
  neutrons: number;
  electrons: number;
  selection: "explicit" | "natural" | "default" | "particle" | "unknown";
  natural: boolean;
  ion_mass_approximation: boolean;
  ion_mass_correction: boolean;
  applied_ionization_energy_eV: number | null;
}
export interface MATElementResult { kind: "element"; element: MATElement; matter: MATMatter }
export interface MATSubstanceResult {
  kind: "substance";
  formula: string;
  composite: MATComposite;
  matter: MATMatter;
}
export interface MATMaterialResult {
  kind: "material";
  expression: string;
  normalization: "number" | "number_fraction" | "mass_fraction";
  reference_count: number;
  composite: MATComposite;
  matter: MATMatter;
}
export type MATResult = MATElementResult | MATSubstanceResult | MATMaterialResult;
export interface MATOptions {
  normalization?: "number" | "number_fraction" | "mass_fraction";
  natural?: boolean;
  numberDensity?: string;
  massDensity?: string;
  volume?: string;
  mass?: string;
}
export function loadMAT(options?: Record<string, unknown>): Promise<{
  element(expression: string, options?: MATOptions): MATElementResult;
  substance(expression: string, options?: MATOptions): MATSubstanceResult;
  material(expression: string, options?: MATOptions): MATMaterialResult;
}>;
