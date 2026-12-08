#include "server.h"

namespace snt::server {

    void register_openapi_route(httplib::Server& server) {
        server.Get("/openapi.json", [](const httplib::Request&, httplib::Response& response) {
            std::string document = R"json({
  "openapi": "3.1.0",
  "info": {
    "title": "SciNumTools REST API",
    "version": ")json" CODE_VERSION R"json(",
    "description": "PUEL evaluation, MAT material calculations, and DIPL environment access. Mounted DIPL projects and DIPH5 environments are read-only startup inputs."
  },
  "security": [{"serviceToken": []}, {}],
  "paths": {
    "/": {
      "get": {"summary": "Service information", "responses": {"200": {"description": "Service and endpoint list"}}}
    },
    "/snt/puq/eval": {
      "get": {
        "summary": "Evaluate a PUEL expression",
        "parameters": [
          {"$ref": "#/components/parameters/expression"},
          {"$ref": "#/components/parameters/inputSystem"}
        ],
        "responses": {"200": {"$ref": "#/components/responses/result"}, "400": {"$ref": "#/components/responses/error"}}
      }
    },
    "/snt/puq/convert": {
      "get": {
        "summary": "Convert a PUEL expression",
        "parameters": [
          {"$ref": "#/components/parameters/expression"},
          {"$ref": "#/components/parameters/inputSystem"},
          {"$ref": "#/components/parameters/outputSystem"},
          {"$ref": "#/components/parameters/outputUnits"},
          {"$ref": "#/components/parameters/outputQuantity"}
        ],
        "responses": {"200": {"$ref": "#/components/responses/result"}, "400": {"$ref": "#/components/responses/error"}}
      }
    },
    "/snt/puq/info": {
      "get": {
        "summary": "Describe a PUEL expression",
        "parameters": [{"$ref": "#/components/parameters/expression"}, {"$ref": "#/components/parameters/inputSystem"}],
        "responses": {"200": {"$ref": "#/components/responses/result"}, "400": {"$ref": "#/components/responses/error"}}
      }
    },
    "/snt/puq/list": {
      "get": {
        "summary": "List PUEL definitions",
        "parameters": [
          {"name": "list", "in": "query", "schema": {"type": "string", "enum": ["prefix", "base", "deriv", "log", "temp", "const", "quant", "sys"]}},
          {"name": "system", "in": "query", "schema": {"type": "string"}}
        ],
        "responses": {"200": {"$ref": "#/components/responses/result"}, "400": {"$ref": "#/components/responses/error"}}
      }
    },
  )json";
#ifdef ENABLE_SNT_MAT
            document += R"json(
    "/snt/mat/element": {
      "get": {
        "summary": "Evaluate one element expression",
        "parameters": [
          {"$ref": "#/components/parameters/expression"},
          {"$ref": "#/components/parameters/natural"},
          {"$ref": "#/components/parameters/numberDensity"},
          {"$ref": "#/components/parameters/massDensity"},
          {"$ref": "#/components/parameters/volume"},
          {"$ref": "#/components/parameters/mass"}
        ],
        "responses": {"200": {"$ref": "#/components/responses/matElement"}, "400": {"$ref": "#/components/responses/error"}}
      }
    },
    "/snt/mat/substance": {
      "get": {
        "summary": "Evaluate one chemical formula",
        "parameters": [
          {"$ref": "#/components/parameters/expression"},
          {"$ref": "#/components/parameters/natural"},
          {"$ref": "#/components/parameters/numberDensity"},
          {"$ref": "#/components/parameters/massDensity"},
          {"$ref": "#/components/parameters/volume"},
          {"$ref": "#/components/parameters/mass"}
        ],
        "responses": {"200": {"$ref": "#/components/responses/matSubstance"}, "400": {"$ref": "#/components/responses/error"}}
      }
    },
    "/snt/mat/material": {
      "get": {
        "summary": "Evaluate one material mixture",
        "parameters": [
          {"$ref": "#/components/parameters/expression"},
          {"$ref": "#/components/parameters/normalization"},
          {"$ref": "#/components/parameters/natural"},
          {"$ref": "#/components/parameters/numberDensity"},
          {"$ref": "#/components/parameters/massDensity"},
          {"$ref": "#/components/parameters/volume"},
          {"$ref": "#/components/parameters/mass"}
        ],
        "responses": {"200": {"$ref": "#/components/responses/matMaterial"}, "400": {"$ref": "#/components/responses/error"}}
      }
    },
  )json";
#endif
            document += R"json(
    "/snt/dip/parse": {
      "post": {
        "summary": "Parse DIPL supplied by the client",
        "description": "Send DIPL text directly, or use multipart uploads with one project part containing a DIPfile and file parts for its referenced relative files.",
        "parameters": [
          {"$ref": "#/components/parameters/request"}, {"$ref": "#/components/parameters/tags"},
          {"$ref": "#/components/parameters/functions"},
          {"$ref": "#/components/parameters/value"}, {"$ref": "#/components/parameters/type"},
          {"name": "output", "in": "query", "schema": {"type": "string", "enum": ["diph5"]}}
        ],
        "requestBody": {"required": true, "content": {
          "text/plain": {"schema": {"type": "string"}},
          "application/octet-stream": {"schema": {"type": "string", "format": "binary"}},
          "multipart/form-data": {"schema": {"type": "object", "required": ["project"], "properties": {"project": {"type": "string", "format": "binary"}, "file": {"type": "array", "items": {"type": "string", "format": "binary"}}}}}
        }},
        "responses": {
          "200": {"description": "Textual result or DIPH5 attachment", "content": {"application/json": {"schema": {"$ref": "#/components/schemas/Result"}}, "application/x-hdf5": {"schema": {"type": "string", "format": "binary"}}}},
          "400": {"$ref": "#/components/responses/error"}
        }
      }
    },
    "/snt/dip/compare": {
      "post": {
        "summary": "Compare two DIPH5 snapshots",
        "description": "Compares evaluated values by default. Full scope also compares persisted metadata, provenance, settings, and manifests.",
        "parameters": [
          {"name": "scope", "in": "query", "schema": {"type": "string", "enum": ["effective", "full"], "default": "effective"}},
          {"name": "format", "in": "query", "schema": {"type": "string", "enum": ["json", "text"], "default": "json"}},
          {"name": "max_details", "in": "query", "schema": {"type": "integer", "minimum": 0, "default": 50}},
          {"name": "max_array_examples", "in": "query", "schema": {"type": "integer", "minimum": 0, "default": 3}}
        ],
        "requestBody": {"required": true, "content": {
          "multipart/form-data": {"schema": {"type": "object", "required": ["before", "after"], "properties": {
            "before": {"type": "string", "format": "binary"},
            "after": {"type": "string", "format": "binary"}
          }}}
        }},
        "responses": {
          "200": {"description": "Comparison summary", "content": {
            "application/json": {"schema": {"type": "object", "required": ["scope", "equal", "added", "removed", "changed", "differences", "omitted"], "properties": {
              "scope": {"type": "string"}, "equal": {"type": "boolean"},
              "added": {"type": "integer"}, "removed": {"type": "integer"}, "changed": {"type": "integer"},
              "differences": {"type": "array", "items": {"type": "object"}}, "omitted": {"type": "integer"}
            }}},
            "text/plain": {"schema": {"type": "string"}}
          }},
          "400": {"$ref": "#/components/responses/error"}
        }
      }
    },
    "/snt/dip/export": {
      "post": {
        "summary": "Export evaluated parameters for a source language",
        "description": "Accepts the same DIPL text or multipart project bundle as /snt/dip/parse and returns the generated declarations as a downloadable attachment.",
        "parameters": [
          {"$ref": "#/components/parameters/functions"},
          {"name": "format", "in": "query", "schema": {"type": "string", "enum": ["cpp", "c", "fortran", "rust", "julia", "json", "yaml"], "default": "cpp"}}
        ],
        "requestBody": {"required": true, "content": {
          "text/plain": {"schema": {"type": "string"}},
          "application/octet-stream": {"schema": {"type": "string", "format": "binary"}},
          "multipart/form-data": {"schema": {"type": "object", "required": ["project"], "properties": {"project": {"type": "string", "format": "binary"}, "file": {"type": "array", "items": {"type": "string", "format": "binary"}}}}}
        }},
        "responses": {
          "200": {"description": "Generated source-language or structured-data attachment", "content": {
            "text/x-c++hdr": {"schema": {"type": "string"}},
            "text/x-chdr": {"schema": {"type": "string"}},
            "text/x-fortran": {"schema": {"type": "string"}},
            "text/x-rust": {"schema": {"type": "string"}},
            "text/x-julia": {"schema": {"type": "string"}},
            "application/json": {"schema": {"type": "object"}},
            "application/yaml": {"schema": {"type": "string"}}
          }},
          "400": {"$ref": "#/components/responses/error"}
        }
      }
    },
    "/snt/dip/report": {
      "post": {
        "summary": "Generate a report from client-supplied DIPL",
        "description": "Accepts the same DIPL text or multipart project bundle as /snt/dip/parse. The complete evaluated environment is documented.",
        "parameters": [
          {"$ref": "#/components/parameters/functions"},
          {"name": "format", "in": "query", "schema": {"type": "string", "enum": ["tex", "pdf", "md", "rst", "html", "typ", "txt", "json"], "default": "tex"}},
          {"name": "input_label", "in": "query", "schema": {"type": "string"}},
          {"name": "title", "in": "query", "schema": {"type": "string"}},
          {"name": "author", "in": "query", "schema": {"type": "string"}},
          {"name": "date", "in": "query", "schema": {"type": "string"}},
          {"name": "version", "in": "query", "schema": {"type": "string"}}
        ],
        "requestBody": {"required": true, "content": {
          "text/plain": {"schema": {"type": "string"}},
          "application/octet-stream": {"schema": {"type": "string", "format": "binary"}},
          "multipart/form-data": {"schema": {"type": "object", "required": ["project"], "properties": {"project": {"type": "string", "format": "binary"}, "file": {"type": "array", "items": {"type": "string", "format": "binary"}}}}}
        }},
        "responses": {
          "200": {"description": "Generated report attachment", "content": {"application/x-tex": {"schema": {"type": "string"}}, "application/pdf": {"schema": {"type": "string", "format": "binary"}}, "text/markdown": {"schema": {"type": "string"}}, "text/x-rst": {"schema": {"type": "string"}}, "text/html": {"schema": {"type": "string"}}, "text/plain": {"schema": {"type": "string"}}, "application/json": {"schema": {"type": "object"}}}},
          "400": {"$ref": "#/components/responses/error"}
        }
      }
    },
    "/snt/dip/environments": {
      "get": {
        "summary": "List startup-mounted environments",
        "responses": {"200": {"description": "Published environment names", "content": {"application/json": {"schema": {"type": "object", "required": ["environments"], "properties": {"environments": {"type": "array", "items": {"type": "string"}}}}}}}}
      }
    },
    "/snt/dip/environment": {
      "get": {
        "summary": "Read a startup-mounted environment",
        "description": "The environment was parsed from a mounted DIPfile or loaded from mounted DIPH5 once during server startup and is read-only.",
        "parameters": [
          {"name": "name", "in": "query", "required": true, "schema": {"type": "string"}},
          {"$ref": "#/components/parameters/request"}, {"$ref": "#/components/parameters/tags"},
          {"$ref": "#/components/parameters/value"}, {"$ref": "#/components/parameters/type"}
        ],
        "responses": {"200": {"$ref": "#/components/responses/result"}, "400": {"$ref": "#/components/responses/error"}}
      }
    }
  },
  )json";
            document += R"json(
  "components": {
    "securitySchemes": {
      "serviceToken": {"type": "http", "scheme": "bearer", "description": "Required on every route when --auth-token-file is configured; a single token grants service-wide access."}
    },
    "parameters": {
      "expression": {"name": "expression", "in": "query", "required": true, "schema": {"type": "string"}},
      "inputSystem": {"name": "input_system", "in": "query", "schema": {"type": "string"}},
      "outputSystem": {"name": "output_system", "in": "query", "schema": {"type": "string"}},
      "outputUnits": {"name": "output_units", "in": "query", "schema": {"type": "string"}},
      "outputQuantity": {"name": "output_quantity", "in": "query", "schema": {"type": "string"}},
      "request": {"name": "request", "in": "query", "schema": {"type": "string"}},
      "tags": {"name": "tags", "in": "query", "schema": {"type": "string"}, "description": "Comma-separated DIPL tags."},
      "functions": {"name": "functions", "in": "query", "schema": {"type": "string"}, "description": "Explicit comma-separated optional function collections, for example materials. None load by default."},
      "value": {"name": "value", "in": "query", "schema": {"type": "boolean"}, "description": "Return one unitless scalar."},
      "type": {"name": "type", "in": "query", "schema": {"type": "string", "enum": ["bool", "integer", "float", "string"]}},
      "natural": {"name": "natural", "in": "query", "schema": {"type": "boolean", "default": true}, "description": "Use natural isotope abundances. Set to false for the deterministic default isotope."},
      "normalization": {"name": "normalization", "in": "query", "schema": {"type": "string", "enum": ["number", "number_fraction", "mass_fraction"], "default": "number_fraction"}},
      "numberDensity": {"name": "number_density", "in": "query", "schema": {"type": "string"}, "description": "Reference-unit number density as a PUEL quantity, for example 2.5e22*cm-3."},
      "massDensity": {"name": "mass_density", "in": "query", "schema": {"type": "string"}, "description": "Mass density as a PUEL quantity, for example 1.02*g/cm3."},
      "volume": {"name": "volume", "in": "query", "schema": {"type": "string"}, "description": "Volume as a PUEL quantity, for example 1*L."},
      "mass": {"name": "mass", "in": "query", "schema": {"type": "string"}, "description": "Total material mass as a PUEL quantity, for example 1*kg."}
    },
    "schemas": {
      "Result": {"type": "object", "required": ["result"], "properties": {"result": {"type": "string"}}},
      "Error": {"type": "object", "required": ["error"], "properties": {"error": {"type": "string"}}},
      "Quantity": {
        "type": "object",
        "required": ["value", "units", "text"],
        "properties": {
          "value": {"type": "number", "description": "Scalar estimate in the returned units."},
          "units": {"type": "string", "description": "Canonical unit expression."},
          "text": {"type": "string", "description": "Formatted quantity including its units."}
        }
      },
      "NullableQuantity": {"oneOf": [{"$ref": "#/components/schemas/Quantity"}, {"type": "null"}]},
      "MatComponent": {
        "type": "object",
        "properties": {
          "expression": {"type": "string"},
          "proportion": {"type": "number"},
          "count": {"type": "number"},
          "mass": {"$ref": "#/components/schemas/Quantity"},
          "protons": {"type": "number"},
          "neutrons": {"type": "number"},
          "electrons": {"type": "number"},
          "number_fraction": {"type": "number"},
          "mass_fraction": {"type": "number"},
          "ion_mass_approximation": {"type": "boolean"},
          "ion_mass_correction": {"type": "boolean"}
        }
      },
      "MatCompositeRow": {
        "type": "object",
        "properties": {
          "expression": {"type": "string"},
          "count": {"type": "number"},
          "mass": {"$ref": "#/components/schemas/Quantity"},
          "protons": {"type": "number"},
          "neutrons": {"type": "number"},
          "electrons": {"type": "number"},
          "number_fraction": {"type": "number"},
          "mass_fraction": {"type": "number"},
          "ion_mass_approximation": {"type": "boolean"},
          "ion_mass_correction": {"type": "boolean"}
        }
      },
      "MatComposite": {
        "type": "object",
        "required": ["components", "sum", "avg"],
        "properties": {
          "components": {"type": "array", "items": {"$ref": "#/components/schemas/MatCompositeRow"}},
          "sum": {"$ref": "#/components/schemas/MatCompositeRow"},
          "avg": {"$ref": "#/components/schemas/MatCompositeRow"}
        }
      },
      "MatMatterRow": {
        "type": "object",
        "properties": {
          "expression": {"type": "string"},
          "number_density": {"$ref": "#/components/schemas/NullableQuantity"},
          "mass_density": {"$ref": "#/components/schemas/NullableQuantity"},
          "count": {"$ref": "#/components/schemas/NullableQuantity"},
          "mass": {"$ref": "#/components/schemas/NullableQuantity"}
        }
      },
      "MatMatter": {
        "type": "object",
        "required": ["components", "sum", "avg"],
        "properties": {
          "volume": {"$ref": "#/components/schemas/NullableQuantity"},
          "mass": {"$ref": "#/components/schemas/NullableQuantity"},
          "mass_density": {"$ref": "#/components/schemas/NullableQuantity"},
          "number_density": {"$ref": "#/components/schemas/NullableQuantity"},
          "total_number_density": {"$ref": "#/components/schemas/NullableQuantity"},
          "components": {"type": "array", "items": {"$ref": "#/components/schemas/MatMatterRow"}},
          "sum": {"$ref": "#/components/schemas/MatMatterRow"},
          "avg": {"$ref": "#/components/schemas/MatMatterRow"}
        }
      },
      "MatElement": {
        "type": "object",
        "properties": {
          "expression": {"type": "string"},
          "element": {"type": "string"},
          "declared_isotope": {"type": "integer"},
          "effective_isotope_number": {"type": "number"},
          "charge": {"type": "integer"},
          "mass": {"$ref": "#/components/schemas/Quantity"},
          "protons": {"type": "number"},
          "neutrons": {"type": "number"},
          "electrons": {"type": "number"},
          "selection": {"type": "string", "enum": ["explicit", "natural", "default", "particle"]},
          "natural": {"type": "boolean"},
          "ion_mass_approximation": {"type": "boolean"},
          "ion_mass_correction": {"type": "boolean"},
          "applied_ionization_energy_eV": {"type": ["number", "null"]}
        }
      },
      "MatElementResult": {
        "type": "object",
        "required": ["kind", "element", "matter"],
        "properties": {
          "kind": {"const": "element"},
          "element": {"$ref": "#/components/schemas/MatElement"},
          "matter": {"$ref": "#/components/schemas/MatMatter"}
        }
      },
      "MatSubstanceResult": {
        "type": "object",
        "required": ["kind", "formula", "composite", "matter"],
        "properties": {
          "kind": {"const": "substance"},
          "formula": {"type": "string"},
          "composite": {"$ref": "#/components/schemas/MatComposite"},
          "matter": {"$ref": "#/components/schemas/MatMatter"}
        }
      },
      "MatMaterialResult": {
        "type": "object",
        "required": ["kind", "expression", "normalization", "reference_count", "composite", "matter"],
        "properties": {
          "kind": {"const": "material"},
          "expression": {"type": "string"},
          "normalization": {"type": "string", "enum": ["number", "number_fraction", "mass_fraction"]},
          "reference_count": {"type": "number"},
          "composite": {"$ref": "#/components/schemas/MatComposite"},
          "matter": {"$ref": "#/components/schemas/MatMatter"}
        }
      }
    },
    "responses": {
      "result": {"description": "Command result", "content": {"application/json": {"schema": {"$ref": "#/components/schemas/Result"}}}},
      "error": {"description": "Invalid input", "content": {"application/json": {"schema": {"$ref": "#/components/schemas/Error"}}}},
      "matElement": {"description": "Typed element result", "content": {"application/json": {"schema": {"$ref": "#/components/schemas/MatElementResult"}}}},
      "matSubstance": {"description": "Typed substance result", "content": {"application/json": {"schema": {"$ref": "#/components/schemas/MatSubstanceResult"}}}},
      "matMaterial": {"description": "Typed material result", "content": {"application/json": {"schema": {"$ref": "#/components/schemas/MatMaterialResult"}}}}
    }
  }
})json";
            response.set_content(document, "application/vnd.oai.openapi+json;version=3.1");
        });
    }

} // namespace snt::server
