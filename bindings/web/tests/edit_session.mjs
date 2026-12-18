import assert from "node:assert/strict";
import { loadDIPL, ValueEditPolicy } from "../index.mjs";

const dipl = await loadDIPL();
const bundle = {
  format: "snt-dipl-project-bundle/1", entry: "DIPfile",
  files: [
    { path: "DIPfile", text: 'code[]\n  file = "sources/model μ.dip"\noverrides[]\n  file = "override μ.dip"\n' },
    { path: "sources/model μ.dip", text: "steps int = 100\r\ndependent int = ({?steps} * 2)\r\n" },
    { path: "override μ.dip", text: "steps = 150 # keep\r\n" },
  ],
};
const session = dipl.editSession(bundle);
try {
  const targets = session.valueEditTargets("steps");
  assert.equal(targets.length, 2);
  const target = targets[0];
  assert.equal(typeof target.id, "string");
  assert.equal(target.location.role, 3);
  assert.equal(target.document, "override μ.dip");
  assert.ok(target.editable && target.literal);
  assert.equal(new TextDecoder().decode(new TextEncoder().encode(session.documentText(target.document))
    .slice(target.range.begin, target.range.end)), "150");
  const preview = session.previewValue(target.id, "200");
  assert.ok(preview.baselineValid && preview.candidateValid);
  assert.equal(preview.comparison.changed, 2);
  assert.deepEqual(preview.comparison.differences.map(d => d.path).sort(), ["dependent", "steps"]);
  assert.equal(session.documentText(target.document), "steps = 150 # keep\r\n");
  for (const value of ['"wrong"', '200\nother int = 9', '200 # hide', '']) {
    const invalid = session.previewValue(target.id, value);
    assert.ok(!invalid.candidateValid && invalid.candidateDiagnostics[0].message);
    assert.throws(() => session.saveValue(target.id, value));
  }
  const foreign = dipl.editSession(bundle);
  try { assert.equal(foreign.previewValue(target.id, "200").candidateValid, false); }
  finally { foreign.dispose(); }
  session.saveValue(target.id, "200");
  assert.equal(session.documentText(target.document), "steps = 200 # keep\r\n");
  assert.equal(session.previewValue(target.id, "300").candidateValid, false);
  assert.throws(() => session.saveValue(target.id, "300"), /stale/);
  assert.equal(bundle.files[2].text, "steps = 150 # keep\r\n");
  const exported = session.exportBundle();
  const model = dipl.parseBundle(exported);
  try { assert.equal(model.describe("dependent").valueText, "400"); }
  finally { model.dispose(); }
  assert.equal(exported.files[2].text, "steps = 200 # keep\r\n");
} finally { session.dispose(); }
session.dispose();
assert.throws(() => session.valueEditTargets("steps"), /disposed/);

const source = dipl.editSession('base int = 2\r\nref int = {?base}\r\ntext str = "old" # keep\r\n');
try {
  let target = source.valueEditTargets("ref")[0];
  assert.equal(source.previewValue(target.id, "4").candidateValid, false);
  source.saveValue(target.id, "4", ValueEditPolicy.ReplaceExpression);
  target = source.valueEditTargets("text")[0];
  source.saveValue(target.id, '"""new\r\nμ text"""');
  assert.equal(source.documentText("parameters.dip"), 'base int = 2\r\nref int = 4\r\ntext str = """new\r\nμ text""" # keep\r\n');
  assert.throws(() => source.previewValue("18446744073709551616", "4"), TypeError);
  assert.throws(() => source.previewValue(target.id, "4", "unknown"), TypeError);
} finally { source.dispose(); }
assert.throws(() => dipl.editSession({ ...bundle, files: [...bundle.files, { path: "../escape.dip", text: "" }] }), TypeError);

const unset = dipl.editSession("value int\n  !setup\n", { allowUnsetSetupValues: true });
try {
  const target = unset.valueEditTargets("value")[0];
  assert.ok(!target.editable && target.unavailableReason);
  assert.equal(unset.previewValue(target.id, "1").candidateValid, false);
} finally { unset.dispose(); }
console.log("DIPL assignment editing passed");
