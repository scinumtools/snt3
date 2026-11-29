#ifndef SNT_API_MAT_JSON_H
#define SNT_API_MAT_JSON_H

#include <snt/api/mat_eval.h>
#include <string>

namespace snt::api {

    /** Serialize an element result for REST clients and other JSON integrations. */
    std::string mat_element_json(const MatElementResult& result);
    /** Serialize a substance result for REST clients and other JSON integrations. */
    std::string mat_substance_json(const MatSubstanceResult& result);
    /** Serialize a material result for REST clients and other JSON integrations. */
    std::string mat_material_json(const MatMaterialResult& result);

} // namespace snt::api

#endif // SNT_API_MAT_JSON_H
