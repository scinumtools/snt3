#include <iostream>
#include <memory>
#include <snt/dip/cursor.h>
#include <snt/dip/dip.h>
#include <snt/val/values.h>
#include <stdexcept>

int main() {
    using namespace snt;
    dip::DIP parser;
    parser.add_function_value(
        "twice", [](const dip::Environment&, const dip::FunctionArguments& args) -> dip::ValueNodeData {
            if (args.size() != 1)
                throw std::invalid_argument("twice requires one argument");
            const val::ArrayValueFloat64 factor(2);
            return {args.front()->value->math_mul(&factor), args.front()->units};
        }
    );
    parser.add_function_value(
        "positive", [](const dip::Environment&, const dip::FunctionArguments& args) -> dip::ValueNodeData {
            if (args.size() != 1 || args.front()->value->get_size() != 1)
                throw std::invalid_argument("positive requires one scalar argument");
            const auto value = val::ArrayValueFloat64(args.front()->value.get()).get_value(0);
            return {std::make_unique<val::ArrayValueBool>(value > 0), std::nullopt};
        }
    );
    parser.add_string(R"DIPL(
input float = 3 cm
result float = (twice(twice({?input})) + 1 cm) m
acceptable bool = (positive(twice({?input})) && ~positive(-1))
)DIPL");
    const auto env = parser.parse(true);
    std::cout << env.get_node("result")->to_string() << '\n';
    std::cout << env.get_node("acceptable")->to_string() << '\n';
    return env["acceptable"].as<bool>() && env["result"].as<double>() == .13 ? 0 : 1;
}
