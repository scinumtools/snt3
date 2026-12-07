#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <snt/exs/operator_function.h>
#include <snt/exs/solver.h>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace {
    using snt::exs::Atom;
    using Function = std::function<double(const std::vector<double>&)>;

    struct Settings : snt::exs::BaseSettings {
        std::map<std::string, Function> functions;
    };

    Atom dispatch(
        const std::string& name,
        const snt::exs::OperatorFunction<Atom>::Arguments& arguments,
        snt::exs::BaseSettings* settings
    ) {
        const auto& functions = static_cast<Settings*>(settings)->functions;
        const auto found = functions.find(name);
        if (found == functions.end())
            throw std::invalid_argument("Unknown function: " + name);
        std::vector<double> values;
        for (const auto* argument : arguments)
            values.push_back(std::get<double>(argument->value));
        return Atom(found->second(values));
    }
} // namespace

int main() {
    using namespace snt::exs;
    Settings settings;
    settings.functions["sum"] = [](const std::vector<double>& values) {
        double result = 0;
        for (double value : values)
            result += value;
        return result;
    };
    settings.functions["twice"] = [](const std::vector<double>& values) {
        if (values.size() != 1)
            throw std::invalid_argument("twice expects one argument");
        return 2 * values.front();
    };
    settings.functions["answer"] = [](const std::vector<double>& values) {
        if (!values.empty())
            throw std::invalid_argument("answer expects no arguments");
        return 42.0;
    };

    Solver<Atom, Settings> solver(settings);
    constexpr int function_operator = NUM_OPERATOR_TYPES;
    solver.operators.append(function_operator, std::make_shared<OperatorFunction<Atom>>(function_operator, dispatch));
    solver.steps.steps.insert(solver.steps.steps.begin(), {GROUP_OPERATION, {function_operator}});

    CompositionGraph graph;
    auto value = solver.eval("sum(twice(3), sum(1, 2, 3), answer())", &graph);
    std::cout << value.to_string() << '\n';               // 54
    std::cout << graph.nodes.at(graph.root).text << '\n'; // sum
    return value.to_string() == "54" && graph.nodes.at(graph.root).children.size() == 3 ? 0 : 1;
}
