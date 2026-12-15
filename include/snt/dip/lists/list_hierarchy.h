#ifndef DIP_HIERARCHY_LIST_H
#define DIP_HIERARCHY_LIST_H

#include <cstddef>
#include <functional>
#include <snt/dip/nodes/node_base.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace snt::dip {

    /**
     * Holds information about a paraent node in the hierarchy
     */
    struct Parent {
        size_t indent;                                   ///< Indent of a parent node
        std::string name;                                ///< Fully qualified node path
        std::vector<Path::CollectionAccess> collections; ///< List of collections in the node path
    };

    /**
     * Information about a collection, keyed or indexed
     */
    struct Collection {
        enum class CoordinateStatus { Ok, InvalidSyntax, Overflow, WrongRank, OutOfRange };

        std::string path;                   ///< Fully qualified path of a collection
        std::vector<std::string> items;     ///< List of collection items
        Path::Kind kind = Path::Kind::None; ///< Collection path kind
        std::vector<std::string> schemas;   ///< List of item schemas
        ValueMetadata metadata;             ///< Metadata attached to this explicit group or collection node.
        std::vector<std::string> children;  ///< Direct named children in declaration order for groups and items
        std::vector<MetadataConstraint> metadata_constraints;
        val::Array::RangeType dimension; ///< Declared extent ranges; empty for an implicit collection
        val::Array::ShapeType shape;     ///< Finalized concrete collection extents
        std::vector<size_t> strides;     ///< Row-major strides derived from `shape`

        /** Parse comma-separated non-negative list coordinates with checked overflow. */
        static CoordinateStatus parse_coordinates(std::string_view text, std::vector<size_t>& coordinates);

        /** Return the canonical comma-separated token for parsed coordinates. */
        static std::string coordinate_token(const std::vector<size_t>& coordinates);

        /** Return the number of coordinates required by a list collection. */
        size_t list_rank() const { return dimension.empty() ? 1 : dimension.size(); }

        /** Parse list coordinates and validate their rank and declared bounds. */
        CoordinateStatus resolve_coordinates(std::string_view text, std::vector<size_t>& coordinates) const;
    };

    /**
     *  The main class that manages node hierarchy
     */
    class HierarchyList {
      private:
        std::vector<Parent> parents;                             ///< List of all parents of a current node hierarchy
        std::unordered_map<std::string, Collection> collections; ///< Map of all registered node collections
        std::unordered_map<std::string, std::unordered_set<std::string>>
            item_lookup;                                             ///< Map keys and canonical list coordinates
        std::unordered_map<std::string, size_t> list_append_indices; ///< Lower bound for the next unoccupied index
        std::vector<std::string> root_children;                  ///< Top-level DIPL children in declaration order

      public:
        /**
         * Register node into the node hierarchy
         *
         * @param node Node that should be registed
         * @param excluded List of node types that will be ignored in a node hierarchy
         */
        void record(
            const BaseNode::PointerType& node,
            const std::vector<NodeDtype>& excluded,
            const std::function<std::string(const std::string&)>& collection_path = {}
        );

        /** Update indentation context without creating nodes or collection items. */
        void record_parent(const BaseNode::PointerType& node);

        /**
         * Get path of the current hierarchy level
         *
         * If indent and path is not provided, method returns the most recent path composed from
         * parents in the stack. When provided, the method returns path relative to the given
         * indent. E.g. if current path is 'foo.bar.baz' and group 'bar' has indent 2, than for
         * input indent 2 and path `crackle`, the following path will be constructed: `foo.crackle`.
         *
         * The paramer `show_item` strips the item from the end of the collection path:
         * e.g. instead of `foo[bar]` only `foo` is returned
         *
         * @param indent Indent of a new node
         * @param path Path name of a new node
         * @param show_item Show collection item at the end of the path
         * @return Path of the current hierarchy level
         */
        const Path get_current_path(size_t indent = 0, const std::string& path = "", bool show_item = true) const;

        /** Canonicalize list coordinates, optionally resolving [] to the current item.
         * Map keys retain their exact spelling. Unknown collection prefixes are left intact.
         */
        std::string resolve_list_selectors(std::string path, bool resolve_empty = true) const;

        /** Return the first unoccupied index for a one-dimensional list append. */
        size_t next_list_index(const std::string& path) const;

        /**
         * Gets a reference on a ll collections
         *
         * @return Map of all collections
         */
        const std::unordered_map<std::string, Collection>& get_collections() const;

        /**
         * Get reference to a specific collection
         *
         * @param path Collection fully qualified path
         * @return Referenc on a collection
         */
        const Collection& get_collection(const std::string& path) const;

        /**
         * Declare a new map or list collection. An empty dimension uses the
         * default open one-dimensional range for map and list collections.
         *
         * @param path Collection fully qualified path
         * @param kind Collection kind (map/list)
         * @param schemas List of schemas applied to collection items
         * @param dimension Declared extent ranges
         */
        void set_collection(
            const std::string& path,
            Path::Kind kind,
            std::vector<std::string> schemas,
            const val::Array::RangeType& dimension = {}
        );

        /** Restore a collection and its item order from persisted environment data.
         * An empty dimension restores an implicit collection without declared constraints.
         */
        void set_collection(
            const std::string& path,
            Path::Kind kind,
            std::vector<std::string> schemas,
            std::vector<std::string> items,
            const val::Array::RangeType& dimension = {}
        );

        /** Validate map/list size constraints and establish row-major list order. */
        void finalize_collections();

        /** Copy evaluated collection structure under a new import path. */
        void import_subtree(const HierarchyList& source, const std::string& source_root, const std::string& target_root);

        /** Names of schemas applied within a selected collection subtree. */
        std::vector<std::string> subtree_schemas(const std::string& source_root) const;

        /** Remove a collection entry after parse-time path bookkeeping is complete. */
        void erase_collection(const std::string& path);

        /** Record schemas applied to an existing group or collection item. */
        void set_schemas(const std::string& path, std::vector<std::string> schemas);
        /** Record a resolved node path in its parent's declaration order. */
        void record_ordered_path(const std::string& path);
        /** Direct top-level DIPL child names in declaration order. */
        const std::vector<std::string>& root_children_order() const { return root_children; }
        /** Merge explicit metadata fields attached to a hierarchy node. */
        void merge_metadata(const std::string& path, const ValueMetadata& metadata);

        /**
         * Test if collection whith the given path exists
         *
         * @param path Collection path that should be found
         * @return Returns true if collection exists, otherwise returns false
         */
        const bool has_collection(const std::string& path) const;

        /**
         * Get number of collections
         *
         * @return Number of collections
         */
        const size_t num_collections() const;
    };

} // namespace snt::dip

#endif // DIP_HIERARCHY_LIST_H
