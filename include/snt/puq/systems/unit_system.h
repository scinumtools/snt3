#ifndef PUQ_UNIT_SYSTEM_H
#define PUQ_UNIT_SYSTEM_H

#include <snt/puq/systems/systems.h>

namespace snt::puq {

    enum class SystemType; ///< Forward definition of the SystemType list

    extern std::unordered_map<SystemType, SystemDataType*>
        SystemMap; ///< Map of sytem types and corresponding pointers to the system data structures

    extern thread_local std::unordered_map<SystemType, SystemDataType> CustomSystemMap; ///< Per-thread custom units

    /**
     * Manages the calling thread's active unit-system registry (`current`).
     *
     * The pointer may reference any unit system registered in `SystemMap`.
     * When a `UnitSystem` instance is opened, the pointer is redirected to
     * the selected unit-system data, while the previously active registry
     * pointer is pushed onto `stack`.
     *
     * Multiple `UnitSystem` instances may be open simultaneously. In that
     * case, they must be closed in the reverse order in which they were
     * opened (LIFO order). Each open operation pushes a new entry onto
     * `stack`, and each close operation restores the previous registry
     * by popping the corresponding entry from the stack. Active systems,
     * nesting stacks, and custom units are independent in each thread.
     * Open and close a context on the same thread.
     */
    class UnitSystem {
      public:
        /**
         * Holds record of an openned unit system
         */
        struct Record {
            SystemType type;
            SystemDataType* data;
            SystemDataType* custom;
        };

      private:
        bool closed;                     ///< Indicates if the current instance of the UnitSystem was manually closed
        static thread_local std::stack<Record> stack; ///< This thread's previous unit systems

      public:
        static thread_local Record current; ///< This thread's current unit system

        /**
         * Set a custom unit into the current unit system record
         *
         * @param name Unit name
         * @param definition Defining unit expression
         * @return Current stack number
         */
        static size_t set_custom_unit(const std::string& name, const std::string& definition);

        /**
         * Constructor of the UnitSystem class
         *
         * @param st Unit system type
         */
        UnitSystem(const SystemType st = SystemType::NONE);

        /**
         *  Destructor of the UnitSystem class
         */
        ~UnitSystem();

        /**
         * Change currently openned unit system
         *
         * @param st New unit system type
         */
        void change(const SystemType st);

        /**
         * Close the currently openned unit system
         */
        void close();

        /**
         * String representation of this class
         *
         * @return String representation
         */
        const std::string to_string() const;
    };

} // namespace snt::puq

#endif // PUQ_UNIT_SYSTEM_H
