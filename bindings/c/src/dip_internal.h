#ifndef SNT_C_DIP_INTERNAL_H
#define SNT_C_DIP_INTERNAL_H

#include "snt/c/dip.h"

#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include <snt/dip/cursor.h>
#include <snt/dip/dip.h>

struct snt_dip {
    snt::dip::DIP parser;
    snt::dip::Environment env;
    bool parsed = false;
};

struct snt_dip_node {
    const snt_dip* owner;
    std::string path;
    std::shared_ptr<const snt::dip::Environment> snapshot;
};

namespace snt::c::dip_detail {

    extern thread_local std::string last_error;

    inline int fail(snt_dip_error* error, const std::exception& exception) {
        last_error = exception.what();
        if (error) {
            error->code = 1;
            error->message = last_error.c_str();
        }
        return 1;
    }

    inline void ok(snt_dip_error* error) {
        if (error) {
            error->code = 0;
            error->message = nullptr;
        }
    }

    inline snt::dip::Cursor cursor(const snt_dip_node* node) {
        if (node && node->snapshot)
            return snt::dip::Cursor(node->snapshot.get(), "value");
        if (!node || !node->owner || !node->owner->parsed)
            throw std::invalid_argument("valid node and parsed environment are required");
        return snt::dip::Cursor(&node->owner->env, node->path);
    }

    inline std::unique_ptr<snt_dip_node> snapshot_node(const snt::dip::ValueNode::PointerType& value) {
        auto environment = std::make_shared<snt::dip::Environment>();
        auto copy = std::dynamic_pointer_cast<snt::dip::ValueNode>(value->clone(snt::dip::Path("value"), 0));
        copy->value_dtype = value->value_dtype;
        environment->hierarchy.record(copy, {});
        environment->nodes.push_back(copy);
        return std::make_unique<snt_dip_node>(snt_dip_node{nullptr, value->path.name, std::move(environment)});
    }

    inline int copy_string(
        const std::string& value, char* buffer, size_t capacity, size_t* required, snt_dip_error* error
    ) {
        if (!required)
            throw std::invalid_argument("required-size output is required");
        *required = value.size() + 1;
        if (!buffer && capacity == 0) {
            ok(error);
            return 0;
        }
        if (!buffer || capacity < *required)
            throw std::invalid_argument("output buffer is too small");
        std::memcpy(buffer, value.c_str(), *required);
        ok(error);
        return 0;
    }

    template <typename F> int node_call(snt_dip_error* error, F&& function) {
        try {
            function();
            ok(error);
            return 0;
        } catch (const std::exception& exception) {
            return fail(error, exception);
        }
    }

} // namespace snt::c::dip_detail

#endif
