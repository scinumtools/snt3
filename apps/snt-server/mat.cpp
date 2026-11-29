#include "server.h"

#include <optional>
#include <snt/api/mat_eval.h>
#include <snt/api/mat_json.h>
#include <snt/mat/matter.h>
#include <snt/puq/quantity.h>

namespace snt::server {

    namespace {

        std::optional<puq::Quantity> quantity_param(const httplib::Request& request, const std::string& name) {
            if (!request.has_param(name))
                return std::nullopt;
            return puq::Quantity(request.get_param_value(name));
        }

        mat::MatterSpec matter_spec(const httplib::Request& request) {
            mat::MatterSpec matter;
            matter.number_density = quantity_param(request, "number_density");
            matter.mass_density = quantity_param(request, "mass_density");
            matter.volume = quantity_param(request, "volume");
            matter.mass = quantity_param(request, "mass");
            return matter;
        }

        bool natural_param(const httplib::Request& request) {
            return !request.has_param("natural") || optional_flag(request, "natural");
        }

    } // namespace

    void register_mat_routes(httplib::Server& server) {
        server.Get("/snt/mat/element", [](const httplib::Request& request, httplib::Response& response) {
            handle_response(response, [&] {
                const auto result = api::evaluate_mat_element(
                    required_param(request, "expression"), natural_param(request), matter_spec(request)
                );
                response.set_content(api::mat_element_json(result), "application/json");
            });
        });

        server.Get("/snt/mat/substance", [](const httplib::Request& request, httplib::Response& response) {
            handle_response(response, [&] {
                const auto result = api::evaluate_mat_substance(
                    required_param(request, "expression"), natural_param(request), matter_spec(request)
                );
                response.set_content(api::mat_substance_json(result), "application/json");
            });
        });

        server.Get("/snt/mat/material", [](const httplib::Request& request, httplib::Response& response) {
            handle_response(response, [&] {
                const std::string normalization =
                    request.has_param("normalization") ? request.get_param_value("normalization") : "number_fraction";
                const auto result = api::evaluate_mat_material(
                    required_param(request, "expression"), normalization, natural_param(request), matter_spec(request)
                );
                response.set_content(api::mat_material_json(result), "application/json");
            });
        });
    }

} // namespace snt::server
