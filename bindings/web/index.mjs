import createDIPLRuntime from "./dist/dipl_web.mjs";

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
