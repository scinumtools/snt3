#include <algorithm>
#include <iostream>
#include <iterator>
#include <limits>
#include <optional>
#include <snt/dip/exceptions.h>
#include <snt/dip/lists/list_hierarchy.h>
#include <utility>

namespace snt::dip {
    namespace {
        bool in_subtree(const std::string& path, const std::string& root) {
            return root.empty() || path == root ||
                   (path.size() > root.size() && path.compare(0, root.size(), root) == 0 &&
                    (path[root.size()] == SIGN_SEPARATOR || path[root.size()] == SIGN_ARRAY_OPEN));
        }

        bool coordinate_syntax(std::string_view text) {
            if (text.empty())
                return false;
            bool digit = false;
            for (const char character : text) {
                if (character == ',') {
                    if (!digit)
                        return false;
                    digit = false;
                } else if (character >= '0' && character <= '9') {
                    digit = true;
                } else {
                    return false;
                }
            }
            return digit;
        }

        std::string dimension_text(const val::Array::RangeType& dimension) {
            std::string result = "[";
            for (size_t i = 0; i < dimension.size(); ++i) {
                if (i)
                    result += ',';
                const auto& range = dimension[i];
                if (range.dmin == 0 && range.dmax == val::Array::max_range)
                    result += ':';
                else if (range.dmin == range.dmax)
                    result += std::to_string(range.dmin);
                else if (range.dmax == val::Array::max_range)
                    result += std::to_string(range.dmin) + ':';
                else if (range.dmin == 0)
                    result += ':' + std::to_string(range.dmax);
                else
                    result += std::to_string(range.dmin) + ':' + std::to_string(range.dmax);
            }
            return result + ']';
        }

        bool matches_dimension(const val::Array::RangeType& dimension, const val::Array::ShapeType& shape) {
            if (dimension.size() != shape.size())
                return false;
            for (size_t i = 0; i < dimension.size(); ++i)
                if (shape[i] < dimension[i].dmin ||
                    (dimension[i].dmax != val::Array::max_range && shape[i] > dimension[i].dmax))
                    return false;
            return true;
        }

        val::Array::RangeType default_collection_dimension() {
            return {{0, val::Array::max_range}};
        }

        std::string unknown_collection_suggestion(
            const std::string& requested, const std::unordered_map<std::string, Collection>& collections
        ) {
            // Scale tolerance with the final path component, not the full qualified path:
            // a long parent path should not make a short misspelled child look plausible.
            const std::size_t leaf_start = requested.find_last_of(".[");
            const std::size_t leaf_length = requested.size() -
                                            (leaf_start == std::string::npos ? 0 : leaf_start + 1);
            const std::size_t max_distance = std::clamp((leaf_length + 2) / 4, std::size_t{2}, std::size_t{4});
            std::optional<std::string> nearest;
            std::size_t nearest_distance = max_distance + 1;
            for (const auto& [candidate, collection] : collections) {
                (void)collection;
                if (candidate.size() > requested.size() + max_distance ||
                    requested.size() > candidate.size() + max_distance)
                    continue;
                std::vector<std::size_t> previous(candidate.size() + 1);
                std::vector<std::size_t> current(candidate.size() + 1);
                for (std::size_t j = 0; j <= candidate.size(); ++j)
                    previous[j] = j;
                for (std::size_t i = 1; i <= requested.size(); ++i) {
                    current[0] = i;
                    for (std::size_t j = 1; j <= candidate.size(); ++j)
                        current[j] = std::min({
                            previous[j] + 1,
                            current[j - 1] + 1,
                            previous[j - 1] + (requested[i - 1] == candidate[j - 1] ? 0u : 1u)
                        });
                    previous.swap(current);
                }
                const std::size_t distance = previous.back();
                if (distance <= max_distance &&
                    (distance < nearest_distance || (distance == nearest_distance && (!nearest || candidate < *nearest)))) {
                    nearest = candidate;
                    nearest_distance = distance;
                }
            }
            if (nearest)
                return "Did you mean `" + *nearest + "`?";
            return "Check whether the collection path is correct.";
        }

        std::string list_coordinates(
            const Collection& collection,
            const std::string& path,
            const std::string& item,
            std::vector<size_t>& coordinates,
            const Line& line
        ) {
            const auto status = collection.resolve_coordinates(item, coordinates);
            if (status == Collection::CoordinateStatus::InvalidSyntax)
                throw dip::EnvironmentException(
                    "Invalid collection coordinates",
                    "The list item `" + item + "` is not a comma-separated list of non-negative coordinates.",
                    "Use coordinates such as `0`, `1,2`, or `3,0,1`.",
                    __FILE__,
                    __LINE__,
                    line
                );
            if (status == Collection::CoordinateStatus::Overflow)
                throw dip::EnvironmentException(
                    "Collection coordinate overflow",
                    "The list item `" + item + "` contains a coordinate outside the supported range.",
                    "Use smaller non-negative list coordinates.",
                    __FILE__,
                    __LINE__,
                    line
                );
            if (status == Collection::CoordinateStatus::WrongRank)
                throw dip::EnvironmentException(
                    "Invalid collection rank",
                    "The list selector `" + item + "` has " + std::to_string(coordinates.size()) +
                        " dimensions, but collection `" + path + "` has " + std::to_string(collection.list_rank()) +
                        ".",
                    "Use exactly one index per declared list dimension.",
                    __FILE__,
                    __LINE__,
                    line
                );
            if (status == Collection::CoordinateStatus::OutOfRange)
                throw dip::EnvironmentException(
                    "Collection item out of range",
                    "The list coordinate `" + item + "` is outside collection `" + path + "` range " +
                        dimension_text(collection.dimension) + ".",
                    "Use coordinates inside the declared list shape.",
                    __FILE__,
                    __LINE__,
                    line
                );
            return Collection::coordinate_token(coordinates);
        }

    } // namespace

    Collection::CoordinateStatus Collection::parse_coordinates(
        std::string_view text, std::vector<size_t>& coordinates
    ) {
        coordinates.clear();
        if (!coordinate_syntax(text))
            return CoordinateStatus::InvalidSyntax;

        constexpr size_t maximum = std::numeric_limits<size_t>::max() - 1;
        size_t start = 0;
        while (start < text.size()) {
            const size_t separator = text.find(',', start);
            const size_t end = separator == std::string_view::npos ? text.size() : separator;
            size_t value = 0;
            for (size_t index = start; index < end; ++index) {
                const size_t digit = static_cast<size_t>(text[index] - '0');
                if (value > (maximum - digit) / 10) {
                    coordinates.clear();
                    return CoordinateStatus::Overflow;
                }
                value = value * 10 + digit;
            }
            coordinates.push_back(value);
            start = end + 1;
        }
        return CoordinateStatus::Ok;
    }

    std::string Collection::coordinate_token(const std::vector<size_t>& coordinates) {
        std::string result;
        for (size_t index = 0; index < coordinates.size(); ++index) {
            if (index)
                result += ',';
            result += std::to_string(coordinates[index]);
        }
        return result;
    }

    Collection::CoordinateStatus Collection::resolve_coordinates(
        std::string_view text, std::vector<size_t>& coordinates
    ) const {
        const auto status = parse_coordinates(text, coordinates);
        if (status != CoordinateStatus::Ok)
            return status;
        if (coordinates.size() != list_rank())
            return CoordinateStatus::WrongRank;
        if (!dimension.empty()) {
            for (size_t axis = 0; axis < dimension.size(); ++axis) {
                const auto dmax = dimension[axis].dmax;
                if (dmax != val::Array::max_range && coordinates[axis] >= dmax)
                    return CoordinateStatus::OutOfRange;
            }
        }
        return CoordinateStatus::Ok;
    }

    void HierarchyList::record_parent(const BaseNode::PointerType& node) {
        while (!parents.empty() && node->indent <= parents.back().indent)
            parents.pop_back();
        parents.push_back({node->indent, node->path.name, node->path.collections});
    }

    void HierarchyList::record(
        const BaseNode::PointerType& node,
        const std::vector<NodeDtype>& excluded,
        const std::function<std::string(const std::string&)>& collection_path
    ) {
        if (node->path.name.empty())
            return;
        for (auto dtype : excluded)
            if (node->dtype == dtype)
                return;
        const auto key_for = [&](const std::string& path) {
            return collection_path ? collection_path(path) : path;
        };
        const auto contains_item = [&](const std::string& path, const std::string& item) {
            const auto lookup = item_lookup.find(path);
            return lookup != item_lookup.end() && lookup->second.count(item) != 0;
        };

        // Close children nodes and register the new parent.
        record_parent(node);

        // Aggregate all path collections.
        std::vector<Path::CollectionAccess> collections_full;
        collections_full.reserve(parents.size() * 2);
        for (const auto& parent : parents)
            collections_full.insert(collections_full.end(), parent.collections.begin(), parent.collections.end());
        if (collections_full.empty())
            throw dip::EnvironmentException(
                "Missing path collection",
                "The node path `" + node->path.name + "` does not belong to any collection.",
                "Check the node path and make sure it is associated with a valid collection.",
                __FILE__,
                __LINE__,
                node->line
            );

        // Resolve fully qualified names of all but the last collection access.
        std::string name_full;
        auto it = collections_full.begin();
        for (; it != std::prev(collections_full.end()); ++it) {
            const auto& cnode = *it;
            if (!name_full.empty())
                name_full += SIGN_SEPARATOR;
            name_full += cnode.path;
            if (cnode.kind == Path::Kind::Group)
                continue;

            const std::string key = key_for(name_full);
            auto itc = collections.find(key);
            if (itc == collections.end())
                throw dip::EnvironmentException(
                    "Unknown collection",
                    "The collection `" + name_full + "` was not found.",
                    unknown_collection_suggestion(name_full, collections),
                    __FILE__,
                    __LINE__,
                    node->line
                );
            const Collection& collection = itc->second;
            if (collection.kind == Path::Kind::Map) {
                if (!cnode.item.empty() && cnode.item.find(',') == std::string::npos &&
                    contains_item(key, cnode.item)) {
                    name_full += "[" + cnode.item + "]";
                    continue;
                }
                throw dip::EnvironmentException(
                    "Unknown collection item",
                    "The item `" + cnode.item + "` was not found in the collection `" + name_full + "`.",
                    "Check whether the collection item name is correct.",
                    __FILE__,
                    __LINE__,
                    node->line
                );
            }
            if (collection.kind == Path::Kind::List) {
                if (cnode.item.empty()) {
                    if (collection.items.empty())
                        throw dip::EnvironmentException(
                            "Unknown collection item",
                            "The list collection `" + name_full + "` does not contain an item yet.",
                            "Declare the item before referencing it.",
                            __FILE__,
                            __LINE__,
                            node->line
                        );
                    name_full += "[" + collection.items.back() + "]";
                    continue;
                }
                std::vector<size_t> coordinates;
                const std::string token = list_coordinates(collection, name_full, cnode.item, coordinates, node->line);
                if (!contains_item(key, token))
                    throw dip::EnvironmentException(
                        "Unknown collection item",
                        "The item `" + token + "` was not found in the collection `" + name_full + "`.",
                        "Check whether the list coordinates are correct.",
                        __FILE__,
                        __LINE__,
                        node->line
                    );
                name_full += "[" + token + "]";
                continue;
            }
            throw dip::EnvironmentException(
                "Invalid collection type",
                "The collection `" + name_full + "` is not a map or list.",
                "Use a map or list collection for items with selectors.",
                __FILE__,
                __LINE__,
                node->line
            );
        }

        // Resolve the final collection access and register any new collection.
        it = std::prev(collections_full.end());
        {
            const auto& cnode = *it;
            if (!name_full.empty())
                name_full += SIGN_SEPARATOR;
            name_full += cnode.path;
            const std::string key = key_for(name_full);
            auto collection = collections.find(key);
            if (cnode.kind == Path::Kind::Group) {
                if (collection == collections.end())
                    collections[key] = Collection{key, {}, Path::Kind::Group, {}};
            } else if (
                cnode.kind == Path::Kind::Item || cnode.kind == Path::Kind::Map || cnode.kind == Path::Kind::List
            ) {
                if (collection == collections.end()) {
                    if (cnode.item.empty()) {
                        collections[key] = Collection{key, {"0"}, Path::Kind::List, {}};
                        item_lookup[key].insert("0");
                        list_append_indices[key] = 1;
                        name_full += "[0]";
                    } else {
                        if (cnode.item.find(',') != std::string::npos)
                            throw dip::EnvironmentException(
                                "Invalid collection item",
                                "The selector `" + cnode.item + "` requires an explicitly declared list collection.",
                                "Declare the list before addressing multidimensional coordinates.",
                                __FILE__,
                                __LINE__,
                                node->line
                            );
                        collections[key] = Collection{key, {cnode.item}, Path::Kind::Map, {}};
                        item_lookup[key].insert(cnode.item);
                        name_full += "[" + cnode.item + "]";
                    }
                    collection = collections.find(key);
                } else if (collection->second.kind == Path::Kind::Map) {
                    if (cnode.item.empty() || cnode.item.find(',') != std::string::npos)
                        throw dip::EnvironmentException(
                            "Invalid collection item",
                            "The map `" + name_full + "` requires a nonempty key without commas.",
                            "Use a single map key inside the brackets.",
                            __FILE__,
                            __LINE__,
                            node->line
                        );
                    if (contains_item(key, cnode.item))
                        throw dip::EnvironmentException(
                            "Duplicate collection item",
                            "The collection `" + name_full + "` already contains the key `" + cnode.item + "`.",
                            "Choose a different key for the collection item.",
                            __FILE__,
                            __LINE__,
                            node->line
                        );
                    collection->second.items.push_back(cnode.item);
                    item_lookup[key].insert(cnode.item);
                    name_full += "[" + cnode.item + "]";
                } else if (collection->second.kind == Path::Kind::List) {
                    if (cnode.item.empty()) {
                        if (collection->second.list_rank() != 1)
                            throw dip::EnvironmentException(
                                "Multidimensional list append",
                                "The list collection `" + name_full + "` has " +
                                    std::to_string(collection->second.list_rank()) + " dimensions.",
                                "Use explicit coordinates for a multidimensional list instead of `[]`.",
                                __FILE__,
                                __LINE__,
                                node->line
                            );
                        const size_t next = next_list_index(key);
                        if (!collection->second.dimension.empty() &&
                            collection->second.dimension[0].dmax != val::Array::max_range &&
                            next >= collection->second.dimension[0].dmax)
                            throw dip::EnvironmentException(
                                "Collection size exceeded",
                                "Appending to `" + name_full + "` would exceed its declared range " +
                                    dimension_text(collection->second.dimension) + ".",
                                "Use fewer list items or widen the declared list shape.",
                                __FILE__,
                                __LINE__,
                                node->line
                            );
                        name_full += "[" + std::to_string(next) + "]";
                        collection->second.items.push_back(std::to_string(next));
                        item_lookup[key].insert(std::to_string(next));
                        list_append_indices[key] = next + 1;
                    } else {
                        std::vector<size_t> coordinates;
                        const std::string token =
                            list_coordinates(collection->second, name_full, cnode.item, coordinates, node->line);
                        const bool exists = contains_item(key, token);
                        if (!exists) {
                            if (collection->second.dimension.empty())
                                throw dip::EnvironmentException(
                                    "Unknown collection item",
                                    "The item `" + token + "` was not found in the collection `" + name_full + "`.",
                                    "Use `[]` to append a one-dimensional list item or declare the list explicitly "
                                    "first.",
                                    __FILE__,
                                    __LINE__,
                                    node->line
                                );
                            collection->second.items.push_back(token);
                            item_lookup[key].insert(token);
                        }
                        name_full += "[" + token + "]";
                    }
                } else {
                    throw dip::EnvironmentException(
                        "Invalid collection type",
                        "The collection `" + name_full + "` is not a map or list.",
                        "Use a map or list collection when adding items with selectors.",
                        __FILE__,
                        __LINE__,
                        node->line
                    );
                }
                const std::string item_key = key_for(name_full);
                if (!collections.count(item_key))
                    collections[item_key] = Collection{item_key, {}, Path::Kind::Item, {}};
            }
        }

        // Register the resolved name and collection set with the node.
        node->path.name = name_full;
        if (node->dtype == NodeDtype::Group && !node->metadata_constraints.empty()) {
            const auto collection = collections.find(key_for(name_full));
            if (collection != collections.end())
                collection->second.metadata_constraints.insert(
                    collection->second.metadata_constraints.end(),
                    node->metadata_constraints.begin(),
                    node->metadata_constraints.end()
                );
        }
        if (collection_path)
            record_ordered_path(collection_path(name_full));
        node->path.collections = std::move(collections_full);
    }

    const Path HierarchyList::get_current_path(size_t indent, const std::string& path, bool show_item) const {
        std::string new_path;
        new_path.reserve(path.size() + parents.size() * 16);
        for (size_t parent = 0; parent < parents.size(); parent++) {
            if (parents[parent].indent >= indent)
                continue;
            if (parent > 0)
                new_path += SIGN_SEPARATOR;
            new_path += parents[parent].name;
        }
        std::string clean_path = path;
        if (!show_item && !clean_path.empty() && clean_path.back() == ']') {
            const auto pos = clean_path.rfind('[');
            if (pos != std::string::npos)
                clean_path.erase(pos);
        }
        if (!clean_path.empty()) {
            if (!new_path.empty())
                new_path += SIGN_SEPARATOR;
            new_path += clean_path;
        }
        return Path(new_path);
    }

    std::string HierarchyList::resolve_list_selectors(std::string path, bool resolve_empty) const {
        size_t position = 0;
        while ((position = path.find('[', position)) != std::string::npos) {
            const size_t end = path.find(']', position);
            if (end == std::string::npos)
                break;
            const auto collection = collections.find(path.substr(0, position));
            if (collection == collections.end() || collection->second.kind != Path::Kind::List) {
                position = end + 1;
                continue;
            }
            std::string token = path.substr(position + 1, end - position - 1);
            if (token.empty()) {
                if (!resolve_empty || collection->second.items.empty()) {
                    position = end + 1;
                    continue;
                }
                token = collection->second.items.back();
            } else {
                std::vector<size_t> coordinates;
                token = list_coordinates(collection->second, collection->first, token, coordinates, {});
            }
            path.replace(position + 1, end - position - 1, token);
            position += token.size() + 2;
        }
        return path;
    }

    size_t HierarchyList::next_list_index(const std::string& path) const {
        const auto& collection = get_collection(path);
        if (collection.kind != Path::Kind::List || collection.list_rank() != 1)
            throw dip::EnvironmentException(
                "Invalid list append",
                "The collection `" + path + "` is not a one-dimensional list.",
                "Use explicit coordinates for a multidimensional list.",
                __FILE__,
                __LINE__
            );
        const auto cached = list_append_indices.find(path);
        size_t next = cached == list_append_indices.end() ? 0 : cached->second;
        const auto occupied = item_lookup.find(path);
        while (occupied != item_lookup.end() && occupied->second.count(std::to_string(next)))
            ++next;
        return next;
    }

    const std::unordered_map<std::string, Collection>& HierarchyList::get_collections() const {
        return collections;
    }

    const Collection& HierarchyList::get_collection(const std::string& path) const {
        auto it = collections.find(path);
        if (it == collections.end()) {
            throw dip::EnvironmentException(
                "Unknown collection",
                "The collection `" + path + "` was not found in the environment hierarchy.",
                unknown_collection_suggestion(path, collections),
                __FILE__,
                __LINE__
            );
        }
        return (it->second);
    }

    void HierarchyList::set_collection(
        const std::string& path,
        Path::Kind kind,
        std::vector<std::string> schemas,
        const val::Array::RangeType& dimension
    ) {
        if (collections.find(path) != collections.end())
            throw dip::EnvironmentException(
                "Duplicate collection",
                "A collection with the path `" + path + "` already exists in the environment hierarchy.",
                "Choose a different collection path.",
                __FILE__,
                __LINE__
            );
        Collection collection{path, {}, kind, std::move(schemas)};
        if (kind == Path::Kind::Map || kind == Path::Kind::List)
            collection.dimension = dimension.empty() ? default_collection_dimension() : dimension;
        if (kind == Path::Kind::Map && !collection.dimension.empty() && collection.dimension.size() != 1)
            throw dip::EnvironmentException(
                "Invalid map shape",
                "Map collections support exactly one shape dimension for their member count.",
                "Use a shape such as `map[3]`, `map[:]`, `map[3:]`, or `map[:3]`.",
                __FILE__,
                __LINE__
            );
        collections[path] = std::move(collection);
        if (kind == Path::Kind::Map || kind == Path::Kind::List)
            item_lookup[path];
    }

    void HierarchyList::set_collection(
        const std::string& path,
        Path::Kind kind,
        std::vector<std::string> schemas,
        std::vector<std::string> items,
        const val::Array::RangeType& dimension
    ) {
        if (collections.find(path) != collections.end())
            throw dip::EnvironmentException(
                "Duplicate collection",
                "A collection with the path `" + path + "` already exists in the environment hierarchy.",
                "Choose a different collection path.",
                __FILE__,
                __LINE__
            );
        Collection collection{path, std::move(items), kind, std::move(schemas)};
        collection.dimension = dimension;
        if (kind == Path::Kind::Map && !collection.dimension.empty() && collection.dimension.size() != 1)
            throw dip::EnvironmentException(
                "Invalid map shape",
                "Map collections support exactly one shape dimension for their member count.",
                "Use a shape such as `map[3]`, `map[:]`, `map[3:]`, or `map[:3]`.",
                __FILE__,
                __LINE__
            );
        collections[path] = std::move(collection);
        if (kind == Path::Kind::Map || kind == Path::Kind::List) {
            auto& lookup = item_lookup[path];
            const auto& restored_items = collections.at(path).items;
            lookup.insert(restored_items.begin(), restored_items.end());
        }
    }

    void HierarchyList::finalize_collections() {
        for (auto& [path, collection] : collections) {
            const auto dimension = collection.dimension.empty() ? default_collection_dimension() : collection.dimension;
            if (collection.kind == Path::Kind::Map) {
                collection.shape = {collection.items.size()};
                collection.strides = {1};
                if (!matches_dimension(dimension, collection.shape))
                    throw dip::EnvironmentException(
                        "Map size mismatch",
                        "The map `" + path + "` has " + std::to_string(collection.items.size()) +
                            " members, which does not match the declared shape " +
                            dimension_text(collection.dimension) + ".",
                        "Add or remove map members, or widen the declared map shape.",
                        __FILE__,
                        __LINE__
                    );
                continue;
            }
            if (collection.kind != Path::Kind::List)
                continue;

            const size_t rank = dimension.size();
            val::Array::ShapeType extents(rank, 0);
            // Exact axes are known from the declaration; ranged axes are inferred from coordinates.
            for (size_t axis = 0; axis < rank; ++axis)
                if (dimension[axis].dmin == dimension[axis].dmax)
                    extents[axis] = dimension[axis].dmin;
            std::vector<std::vector<size_t>> coordinates;
            coordinates.reserve(collection.items.size());
            for (const auto& item : collection.items) {
                std::vector<size_t> parsed;
                if (list_coordinates(collection, path, item, parsed, {}) != item)
                    throw dip::EnvironmentException(
                        "Invalid stored list coordinate",
                        "The stored list coordinate `" + item + "` is not canonical.",
                        "Store list coordinates using their canonical decimal tokens.",
                        __FILE__,
                        __LINE__
                    );
                for (size_t axis = 0; axis < rank; ++axis)
                    extents[axis] = std::max(extents[axis], parsed[axis] + 1);
                coordinates.push_back(std::move(parsed));
            }

            if (!matches_dimension(dimension, extents)) {
                std::string actual = "[";
                for (size_t axis = 0; axis < extents.size(); ++axis) {
                    if (axis)
                        actual += ',';
                    actual += std::to_string(extents[axis]);
                }
                actual += ']';
                throw dip::EnvironmentException(
                    "List shape mismatch",
                    "The list `" + path + "` has shape " + actual + ", which does not match the declared range " +
                        dimension_text(collection.dimension) + ".",
                    "Adjust the list items to satisfy the declared shape.",
                    __FILE__,
                    __LINE__
                );
            }

            size_t count = std::find(extents.begin(), extents.end(), 0) == extents.end() ? 1 : 0;
            for (const auto extent : extents) {
                if (extent != 0 && count > std::numeric_limits<size_t>::max() / extent)
                    throw dip::EnvironmentException(
                        "List shape is too large",
                        "The finalized shape of list collection `" + path + "` exceeds the platform size limit.",
                        "Reduce the list extents.",
                        __FILE__,
                        __LINE__
                    );
                count *= extent;
            }
            if (count != collection.items.size())
                throw dip::EnvironmentException(
                    "Incomplete list shape",
                    "The list `" + path + "` declares a dense shape with " + std::to_string(count) +
                        " positions, but contains " + std::to_string(collection.items.size()) + " items.",
                    "Define every coordinate in the declared list shape.",
                    __FILE__,
                    __LINE__
                );

            std::vector<size_t> strides(rank, 1);
            for (size_t axis = rank; axis-- > 1;) {
                if (extents[axis] && strides[axis] > (std::numeric_limits<size_t>::max)() / extents[axis])
                    throw dip::EnvironmentException(
                        "List shape is too large",
                        "The row-major strides of list `" + path + "` exceed the platform size limit.",
                        "Reduce the list extents.",
                        __FILE__,
                        __LINE__
                    );
                strides[axis - 1] = strides[axis] * extents[axis];
            }

            std::vector<std::string> ordered(count);
            std::vector<bool> filled(count, false);
            for (size_t item = 0; item < collection.items.size(); ++item) {
                size_t offset = 0;
                for (size_t axis = 0; axis < rank; ++axis)
                    offset += coordinates[item][axis] * strides[axis];
                if (filled[offset])
                    throw dip::EnvironmentException(
                        "Duplicate list coordinate",
                        "The list `" + path + "` contains coordinate `" + collection.items[item] + "` more than once.",
                        "Remove the duplicate list item.",
                        __FILE__,
                        __LINE__
                    );
                filled[offset] = true;
                ordered[offset] = collection.items[item];
            }
            for (size_t offset = 0; offset < count; ++offset)
                if (!filled[offset])
                    throw dip::EnvironmentException(
                        "Incomplete list shape",
                        "The list `" + path + "` is missing one or more coordinates in its dense shape.",
                        "Define every coordinate in the declared list shape.",
                        __FILE__,
                        __LINE__
                    );

            collection.shape = std::move(extents);
            collection.strides = std::move(strides);
            collection.items = std::move(ordered);
        }
    }

    void HierarchyList::import_subtree(
        const HierarchyList& source, const std::string& source_root, const std::string& target_root
    ) {
        const std::string destination = target_root.empty() ? source_root : target_root;
        std::vector<Collection> selected;
        for (const auto& [path, collection] : source.collections) {
            if (!in_subtree(path, source_root))
                continue;
            std::string mapped;
            if (source_root.empty()) {
                mapped = destination.empty() ? path : destination + std::string(1, SIGN_SEPARATOR) + path;
            } else if (path == source_root) {
                mapped = destination;
            } else {
                mapped = destination + path.substr(source_root.size());
            }
            if (mapped.empty())
                continue;
            Collection copy = collection;
            copy.path = mapped;
            selected.push_back(std::move(copy));
        }

        // A whole-source import introduces its destination group even when the
        // source's first evaluated value is inside a keyed collection.
        if (source_root.empty() && !destination.empty() && !has_collection(destination))
            collections[destination] = Collection{destination, {}, Path::Kind::Group, {}};
        if (!destination.empty())
            record_ordered_path(destination);

        for (auto& copy : selected) {
            const auto existing = collections.find(copy.path);
            if (existing == collections.end()) {
                if (copy.kind == Path::Kind::Map || copy.kind == Path::Kind::List) {
                    auto& lookup = item_lookup[copy.path];
                    lookup.insert(copy.items.begin(), copy.items.end());
                }
                collections.emplace(copy.path, std::move(copy));
                continue;
            }
            if (existing->second.kind != copy.kind)
                throw dip::EnvironmentException(
                    "Invalid imported collection type",
                    "The imported collection `" + copy.path + "` has a different type from the existing collection.",
                    "Import it under a different path or use collections of the same type.",
                    __FILE__, __LINE__
                );
            const auto append_unique = [](auto& target, const auto& values) {
                for (const auto& value : values)
                    if (std::find(target.begin(), target.end(), value) == target.end())
                        target.push_back(value);
            };
            append_unique(existing->second.items, copy.items);
            if (existing->second.kind == Path::Kind::Map || existing->second.kind == Path::Kind::List) {
                auto& lookup = item_lookup[copy.path];
                lookup.insert(existing->second.items.begin(), existing->second.items.end());
            }
            append_unique(existing->second.children, copy.children);
            append_unique(existing->second.schemas, copy.schemas);
        }
    }

    std::vector<std::string> HierarchyList::subtree_schemas(const std::string& source_root) const {
        std::vector<std::string> result;
        for (const auto& [path, collection] : collections) {
            if (!in_subtree(path, source_root))
                continue;
            for (const auto& schema : collection.schemas)
                if (std::find(result.begin(), result.end(), schema) == result.end())
                    result.push_back(schema);
        }
        std::sort(result.begin(), result.end());
        return result;
    }

    void HierarchyList::set_schemas(const std::string& path, std::vector<std::string> schemas) {
        get_collection(path);
        collections.at(path).schemas = std::move(schemas);
    }

    void HierarchyList::record_ordered_path(const std::string& path) {
        if (path.empty())
            return;
        const auto append_unique = [](std::vector<std::string>& values, const std::string& value) {
            if (std::find(values.begin(), values.end(), value) == values.end())
                values.push_back(value);
        };

        std::string current;
        size_t position = 0;
        while (position < path.size()) {
            if (path[position] == '.') {
                ++position;
                continue;
            }
            if (path[position] == '[') {
                const size_t end = path.find(']', position);
                if (end == std::string::npos)
                    return;
                current += path.substr(position, end - position + 1);
                position = end + 1;
                continue;
            }

            const size_t start = position;
            while (position < path.size() && path[position] != '.' && path[position] != '[')
                ++position;
            const std::string name = path.substr(start, position - start);
            if (name.empty())
                return;

            if (current.empty()) {
                append_unique(root_children, name);
                current = name;
                continue;
            }

            const auto parent = collections.find(current);
            if (parent != collections.end() &&
                (parent->second.kind == Path::Kind::Group || parent->second.kind == Path::Kind::Item))
                append_unique(parent->second.children, name);
            current += SIGN_SEPARATOR + name;
        }
    }

    void HierarchyList::merge_metadata(const std::string& path, const ValueMetadata& metadata) {
        if (!has_collection(path))
            collections[path] = Collection{path, {}, Path::Kind::Group, {}};
        collections.at(path).metadata.merge_explicit(metadata);
    }

    void HierarchyList::erase_collection(const std::string& path) {
        collections.erase(path);
        item_lookup.erase(path);
        list_append_indices.erase(path);
    }

    const bool HierarchyList::has_collection(const std::string& path) const {
        return collections.find(path) != collections.end();
    }

    const size_t HierarchyList::num_collections() const {
        return collections.size();
    }

} // namespace snt::dip
