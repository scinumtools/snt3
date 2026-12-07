#include "functions.h"

#include <map>
#include <mutex>
#include <stdexcept>
#include <string>

namespace snt::dip {
    namespace {
        struct Providers {
            std::mutex mutex;
            std::map<std::string, FunctionModuleRegistrar> modules;
        };
        Providers& providers() {
            static Providers instance;
            return instance;
        }
    } // namespace

    void register_function_module_provider(const std::string& module, FunctionModuleRegistrar registrar) {
        auto& registry = providers();
        const std::lock_guard<std::mutex> lock(registry.mutex);
        const auto found = registry.modules.find(module);
        if (!registrar || module.empty() || (found != registry.modules.end() && found->second != registrar))
            throw std::invalid_argument("Invalid or conflicting DIPL function module provider: " + module);
        registry.modules[module] = registrar;
    }

    void register_function_module([[maybe_unused]] FunctionList& functions, const std::string& module) {
        if (module == "materials") {
#ifdef SNT_DIP_ENABLE_MAT
            register_mat_functions(functions);
            return;
#else
            throw std::invalid_argument("Function module `materials` is unavailable in this build; enable ENABLE_MAT.");
#endif
        }
        FunctionModuleRegistrar registrar = nullptr;
        {
            auto& registry = providers();
            const std::lock_guard<std::mutex> lock(registry.mutex);
            const auto found = registry.modules.find(module);
            if (found != registry.modules.end())
                registrar = found->second;
        }
        if (registrar) {
            registrar(functions);
            return;
        }
        if (module == "hdf5")
            throw std::invalid_argument("Function module `hdf5` is unavailable; link the snt-dip-hdf5 adapter.");
        throw std::invalid_argument("Unknown DIPL function module: `" + module + "`.");
    }

} // namespace snt::dip
