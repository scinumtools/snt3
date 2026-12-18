import { loadDIPL, loadMAT, loadPUQ } from "../index.mjs";
import "./edit_session.mjs";

const dipl = await loadDIPL();
if (dipl.validate('water mat_substance("H2O")').valid)
  throw new Error("DIPL loaded optional functions automatically");
const hdf5 = await loadDIPL({ functions: ["hdf5"] });
const hdf5Validation = hdf5.validate("value float = 1");
if (hdf5Validation.valid || !hdf5Validation.diagnostic?.message.includes("hdf5"))
  throw new Error("WASM did not reject the unavailable native HDF5 collection");
const materials = await loadDIPL({ functions: ["materials"] });
const materialModel = materials.parse('formula str = "H2O"\nwater mat_substance({?formula})');
if (materialModel.describe("water.protons").valueText !== "10")
  throw new Error("Explicit materials collection failed");
const materialExpression = materials.parse(
  'protons float = (2 * mat_element_protons("Fe") + sqrt( 9 ))\n' +
  'iron bool = (mat_element_protons(mat_element_expression("Fe")) == 26)',
);
if (materialExpression.describe("protons").valueText !== "55" ||
    materialExpression.describe("iron").valueText !== "true")
  throw new Error("WASM registered functions failed inside expressions");
materialExpression.dispose();
const materialChanged = materialModel.withOverride('formula = "CO2"');
if (materialChanged.describe("water.protons").valueText !== "22")
  throw new Error("Override lost the selected function collection");
materialChanged.dispose();
materialModel.dispose();
const source = [
  "$schema settings",
  "  distance float = 24 m",
  "  duration float = 8 s",
  "  speed float = ({?simulation.distance} / {?simulation.duration}) m/s",
  "simulation : settings",
].join("\n");

const model = dipl.parse(source);
const labeled = dipl.parse('level int = 2\n  !options [1, 2]\n  !labels ["Low", "High"]');
if (JSON.stringify(labeled.describe("level").optionLabels) !== JSON.stringify(["Low", "High"]))
  throw new Error("WASM option labels were not exposed");
labeled.dispose();
if (model.describe("simulation.speed").valueText !== "3")
  throw new Error("WASM evaluation differs from the expected C++ result");
const batch = model.describeMany(["simulation.speed", "simulation.distance"]);
if (batch.length !== 2 || batch[0].path !== "simulation.speed" ||
    JSON.stringify(batch[0]) !== JSON.stringify(model.describe("simulation.speed")) ||
    batch[1].path !== "simulation.distance" ||
    JSON.stringify(batch[1]) !== JSON.stringify(model.describe("simulation.distance")))
  throw new Error("WASM bulk descriptions differ from individual descriptions");
if (model.schemas().definitions[0].id !== "settings")
  throw new Error("WASM schema inspection failed");
const changed = model.withOverride("simulation.distance = 32 m");
if (changed.describe("simulation.speed").valueText !== "4")
  throw new Error("WASM override reevaluation failed");
const invalid = dipl.validate(source, "missing = 1");
if (invalid.valid || !invalid.diagnostic?.code)
  throw new Error("WASM diagnostics failed");
const project = {
  units: [{ name: "furlong", text: "201.168*m" }],
  schemas: [{ name: "settings", text: "distance float = 1 furlong\nduration float = 8 s" }],
  code: [
    { name: "model.dip", text: "simulation : settings" },
    { name: "derived.dip", text: "speed float = ({?simulation.distance} / {?simulation.duration}) m/s" },
  ],
};
const projectModel = dipl.parseProject(project);
if (Math.abs(Number(projectModel.describe("speed").valueText) - 25.146) > 1e-10)
  throw new Error("WASM in-memory project evaluation failed");
const projectChanged = projectModel.withOverride("simulation.distance = 2 furlong");
if (Math.abs(Number(projectChanged.describe("speed").valueText) - 50.292) > 1e-10)
  throw new Error("WASM in-memory project override failed");
const projectInvalid = dipl.validateProject(project, "unknown = 1");
if (projectInvalid.valid || !projectInvalid.diagnostic?.code)
  throw new Error("WASM in-memory project validation failed");
projectChanged.dispose();
projectModel.dispose();
const bundle = {
  format: "snt-dipl-project-bundle/1",
  entry: "DIPfile",
  files: [
    { path: "DIPfile", text: 'sources[]\n  name = "data"\n  filepath = "measurements.dipt"\ncode[]\n  file = "model.dip"\n' },
    { path: "measurements.dipt", text: "time float s\nmass float kg\n---\n0 1\n1 3\n" },
    { path: "model.dip", text: "measurements table = {data}\nscale float = 2\nresult float = ({?scale} * 3)\n" },
  ],
};
const bundled = dipl.parseBundle(bundle);
if (bundled.describe("result").valueText !== "6" || bundled.describe("measurements.mass").units !== "kg")
  throw new Error("WASM source-backed project evaluation failed");
const bundledOverride = bundled.withOverride("scale = 4");
if (bundledOverride.describe("result").valueText !== "12")
  throw new Error("WASM source-backed project override failed");
const missingBundle = { ...bundle, files: bundle.files.filter((file) => file.path !== "measurements.dipt") };
const missingValidation = dipl.validateBundle(missingBundle);
if (missingValidation.valid || missingValidation.diagnostic?.message !== "Missing bundled source")
  throw new Error("WASM did not report a missing bundled source");
bundledOverride.dispose();
bundled.dispose();
changed.dispose();
model.dispose();
console.log("DIPL WebAssembly smoke test passed");

const puq = await loadPUQ();
if (!puq.systems().includes("SI") || puq.convert("35*eV", "J") !== "5.60762e-18*J")
  throw new Error("WASM PUQ conversion failed");
if (puq.convert("12*statA", "A", {
  inputSystem: "ESU", outputSystem: "SI", outputQuantity: "I",
}) !== "4.00277e-9*A")
  throw new Error("WASM contextual PUQ conversion failed");
let incompatibleRejected = false;
try { puq.convert("1*m", "s"); } catch { incompatibleRejected = true; }
if (!incompatibleRejected)
  throw new Error("WASM PUQ accepted incompatible dimensions");
for (const expression of ["35**eV", "1*m/", "*m"]) {
  let syntaxRejected = false;
  try { puq.convert(expression, "J"); } catch (error) {
    syntaxRejected = String(error).includes("Invalid expression syntax");
  }
  if (!syntaxRejected)
    throw new Error(`WASM PUQ accepted malformed expression: ${expression}`);
}
try {
  puq.convert("35*eV", "Jddd");
  throw new Error("WASM PUQ accepted an unknown target unit");
} catch (error) {
  if (error.message !== "Unknown unit base" ||
      !error.details.includes("Jddd") || !error.suggestion ||
      [error.message, error.details, error.suggestion].some((text) => text.includes("/home/runner/"))) {
    throw error;
  }
}
console.log("PUQ WebAssembly smoke test passed");

const mat = await loadMAT();
const carbon = mat.element("C{13+2}");
if (carbon.kind !== "element" || carbon.element.charge !== 2 || carbon.element.electrons !== 4 ||
    carbon.element.mass.units !== "u" || Math.abs(carbon.element.mass.value - 13.002258) > 1e-6)
  throw new Error("WASM MAT element evaluation failed");
const water = mat.substance("H2O");
if (water.kind !== "substance" || water.composite.components.length !== 2 ||
    Math.abs(water.composite.sum.mass.value - 18.015286) > 1e-6)
  throw new Error("WASM MAT substance evaluation failed");
const brine = mat.material("0.965 <H2O> 0.035 <NaCl>", {
  normalization: "mass_fraction", massDensity: "1.02*g/cm3", volume: "1*L",
});
if (brine.kind !== "material" || brine.normalization !== "mass_fraction" ||
    Math.abs(brine.matter.mass.value - 1020) > 1e-9 || brine.matter.mass.units !== "g")
  throw new Error("WASM MAT material evaluation failed");
let matRejected = false;
try { mat.substance("H2O)"); } catch (error) { matRejected = Boolean(error.details || error.suggestion); }
if (!matRejected)
  throw new Error("WASM MAT accepted an invalid formula");
console.log("MAT WebAssembly smoke test passed");
