import createDIPLRuntime from "./dist/dipl_web.mjs";

export const ValueEditPolicy = Object.freeze({
  LiteralOnly: "LiteralOnly", ReplaceExpression: "ReplaceExpression",
});

let editSequence = 0;
const bundlePath = path => {
  if (typeof path !== "string" || !path || path.includes("\\") || path.includes("\0") ||
      path.split("/").some(part => !part || part === "." || part === ".."))
    throw new TypeError("Bundle paths must be normalized relative paths using '/'");
  return path;
};
const editArguments = (id, value, policy) => {
  if (typeof id !== "string" || !/^[0-9]+$/.test(id) || BigInt(id) > 18446744073709551615n)
    throw new TypeError("Target IDs must be uint64 decimal strings");
  if (typeof value !== "string") throw new TypeError("Value must be DIPL text");
  if (!Object.values(ValueEditPolicy).includes(policy)) throw new TypeError("Unknown value edit policy");
};

/** Native EditSession operating on a private copy in the WebAssembly filesystem.
 * Obtain one with loadDIPL().editSession(); exportBundle() returns the edited text.
 */
export class EditSession {
  constructor(runtime, input, { allowUnsetSetupValues = false } = {}) {
    const bundle = typeof input === "string"
      ? { format: "snt-dipl-project-bundle/1", entry: "parameters.dip",
          files: [{ path: "parameters.dip", text: input }] } : input;
    if (!bundle || bundle.format !== "snt-dipl-project-bundle/1" || !Array.isArray(bundle.files))
      throw new TypeError("Expected DIPL source text or a project bundle");
    const entry = bundlePath(bundle.entry);
    if (entry.includes("/")) throw new TypeError("Bundle entry must be at its root");
    const seen = new Set();
    const files = bundle.files.map(file => {
      const path = bundlePath(file.path);
      if (seen.has(path) || typeof file.text !== "string") throw new TypeError("Invalid or duplicate bundled file");
      seen.add(path);
      return { path, text: file.text };
    });
    if (!seen.has(entry)) throw new TypeError("Bundle is missing its entry file");
    this.runtime = runtime;
    this.bundle = { format: bundle.format, entry, files };
    this.root = `/snt-edit-${++editSequence}`;
    const fs = runtime.FS;
    fs.mkdir(this.root);
    try {
      for (const file of files) {
        const path = `${this.root}/${file.path}`;
        fs.mkdirTree(path.slice(0, path.lastIndexOf("/")));
        fs.writeFile(path, file.text, { encoding: "utf8" });
      }
      this.native = new runtime.NativeEditSession(`${this.root}/${entry}`, allowUnsetSetupValues);
    } catch (error) {
      this.dispose();
      throw error;
    }
  }
  _open() { if (!this.native) throw new Error("EditSession is disposed"); }
  containsDocument(path) { this._open(); return this.native.containsDocument(path); }
  documentText(path) {
    this._open();
    if (!this.containsDocument(path)) throw new RangeError("Document is not in this session");
    return this.native.documentText(path);
  }
  valueEditTargets(path) { this._open(); return this.native.valueEditTargets(path); }
  previewValue(id, value, policy = ValueEditPolicy.LiteralOnly) {
    this._open();
    editArguments(id, value, policy);
    return this.native.previewValue(id, value, policy);
  }
  saveValue(id, value, policy = ValueEditPolicy.LiteralOnly) {
    this._open();
    editArguments(id, value, policy);
    const error = this.native.saveValue(id, value, policy);
    if (error !== null) throw new Error(error);
  }
  exportBundle() {
    this._open();
    return { ...this.bundle, files: this.bundle.files.map(file => ({
      path: file.path, text: this.containsDocument(file.path) ? this.documentText(file.path) : file.text,
    })) };
  }
  dispose() {
    if (this.native) { this.native.delete(); this.native = null; }
    if (this.root) {
      const fs = this.runtime.FS;
      const remove = path => {
        for (const name of fs.readdir(path).filter(name => name !== "." && name !== "..")) {
          const child = `${path}/${name}`;
          if (fs.isDir(fs.stat(child).mode)) remove(child);
          else fs.unlink(child);
        }
        fs.rmdir(path);
      };
      remove(this.root);
      this.root = null;
    }
  }
}

export class DIPLModel {
  constructor(runtime, native) {
    this.runtime = runtime;
    this.native = native;
  }

  paths() { return this.native.paths(); }
  describe(path, maxValueElements = 16) {
    return this.native.describe(path, maxValueElements);
  }
  describeMany(paths, maxValueElements = 16) {
    return this.native.describeMany(paths, maxValueElements);
  }
  schemas() { return this.native.schemas(); }
  withOverride(body) {
    return new DIPLModel(this.runtime, this.native.withOverride(body));
  }
  dispose() {
    if (this.native) {
      this.native.delete();
      this.native = null;
    }
  }
}

export async function loadDIPL(options = {}) {
  const { functions = [], ...runtimeOptions } = options;
  if (!Array.isArray(functions) || functions.some(name => typeof name !== "string"))
    throw new TypeError("functions must be an array of module names");
  const modules = [...functions];
  const runtime = await createDIPLRuntime(runtimeOptions);
  return {
    editSession(input, options) { return new EditSession(runtime, input, options); },
    parse(source) { return new DIPLModel(runtime, runtime.parseDIPL(source, "", modules)); },
    parseProject(project) {
      return new DIPLModel(runtime, runtime.parseProjectDIPL(project, "", modules));
    },
    parseBundle(bundle) {
      return new DIPLModel(runtime, runtime.parseBundleDIPL(bundle, "", modules));
    },
    validate(source, overrideBody = "") {
      return runtime.validateDIPL(source, overrideBody, modules);
    },
    validateProject(project, overrideBody = "") {
      return runtime.validateProjectDIPL(project, overrideBody, modules);
    },
    validateBundle(bundle, overrideBody = "") {
      return runtime.validateBundleDIPL(bundle, overrideBody, modules);
    },
  };
}

/** Load the PUQ converter backed by the same C++ implementation as the CLI. */
export async function loadPUQ(options = {}) {
  const runtime = await createDIPLRuntime(options);
  return {
    systems() { return runtime.puqSystems(); },
    convert(expression, outputUnits, { inputSystem = "", outputSystem = "", outputQuantity = "" } = {}) {
      const result = runtime.convertPUQ(expression, outputUnits, inputSystem, outputSystem, outputQuantity);
      if (result.error) {
        const error = new Error(result.error.message);
        error.details = result.error.details || "";
        error.suggestion = result.error.suggestion || "";
        throw error;
      }
      return result.value;
    },
  };
}

/** Load the MAT calculator backed by the same C++ implementation as the CLI. */
export async function loadMAT(options = {}) {
  const runtime = await createDIPLRuntime(options);
  const evaluate = (operation, expression, {
    normalization = "number_fraction",
    natural = true,
    numberDensity = "",
    massDensity = "",
    volume = "",
    mass = "",
  } = {}) => {
    const result = runtime.evaluateMAT(operation, expression, normalization, natural,
      numberDensity, massDensity, volume, mass);
    if (result.error) {
      const error = new Error(result.error.message);
      error.details = result.error.details || "";
      error.suggestion = result.error.suggestion || "";
      throw error;
    }
    return JSON.parse(result.value);
  };
  return {
    element(expression, options) { return evaluate("element", expression, options); },
    substance(expression, options) { return evaluate("substance", expression, options); },
    material(expression, options) { return evaluate("material", expression, options); },
  };
}
