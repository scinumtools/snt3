#include <benchmark/benchmark.h>
#include <snt/dip/dip.h>
#include <snt/dip/inspect/inspector.h>
#include <snt/val/values.h>

#include <stdexcept>
#include <string>

namespace {
    using namespace snt;

    enum class Workload { Literal, Expression, Function };

    dip::Environment parse(const std::string& source, bool record_graph = false) {
        dip::DIP parser;
        parser.add_function_value("echo", [](const dip::Environment&, const dip::FunctionArguments& args) {
            return dip::ValueNodeData{args.at(0)->value->clone(), args.at(0)->units};
        });
        parser.add_string(source);
        return parser.parse(record_graph);
    }

    void BM_DipEvaluate(benchmark::State& state, Workload workload, bool record_graph) {
        const auto count = static_cast<std::size_t>(state.range(0));
        std::string source = "base float = 1.0\n";
        for (std::size_t index = 0; index < count; ++index) {
            source += "p" + std::to_string(index) + " float = ";
            switch (workload) {
            case Workload::Literal: source += "1.0\n"; break;
            case Workload::Expression: source += "({?base} + 2.0)\n"; break;
            case Workload::Function: source += "echo({?base})\n"; break;
            }
        }
        const auto checked = parse(source, record_graph);
        if (checked.nodes.size() != count + 1)
            throw std::runtime_error("Evaluation benchmark produced an unexpected node count");
        const auto value = checked.get_node("p" + std::to_string(count - 1))->value->to_string();
        if (value != (workload == Workload::Expression ? "3" : "1"))
            throw std::runtime_error("Evaluation benchmark produced an unexpected value");
        for (auto _ : state) {
            auto environment = parse(source, record_graph);
            benchmark::DoNotOptimize(environment.nodes.size());
        }
        state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(count));
    }

    std::string make_records(std::size_t count, bool indexed) {
        std::string source = indexed ? "persons list\n" : "persons map\n";
        for (std::size_t index = 0; index < count; ++index) {
            source += indexed ? "persons[]\n" : "persons[p" + std::to_string(index) + "]\n";
            source += "  name str = \"Ada\"\n  surname str = \"Lovelace\"\n  age int = 36\n";
        }
        return source;
    }

    void BM_DipRecords(benchmark::State& state, bool indexed, bool text) {
        const auto count = static_cast<std::size_t>(state.range(0));
        const auto environment = parse(make_records(count, indexed));
        const dip::Inspector inspector(environment);
        dip::RecordQuery query;
        query.collection = "persons";
        query.fields = {"name", "surname", "age"};
        query.limit = std::nullopt;
        const auto checked = inspector.records(query);
        if (checked.total != count || checked.items.size() != count)
            throw std::runtime_error("Record benchmark produced an unexpected row count");
        for (const auto& item : checked.items)
            for (const auto& field : item.fields)
                if (!field.present)
                    throw std::runtime_error("Record benchmark lost a requested field");
        const auto rendered = inspector.records_text(query, dip::RecordFormat::Tsv);
        const std::string row = "Ada\tLovelace\t36\n";
        if (rendered.size() != count * row.size())
            throw std::runtime_error("Record benchmark produced unexpected TSV output");
        for (std::size_t offset = 0; offset < rendered.size(); offset += row.size())
            if (rendered.compare(offset, row.size(), row) != 0)
                throw std::runtime_error("Record benchmark produced incorrect cell values");
        for (auto _ : state) {
            if (text) {
                auto result = inspector.records_text(query, dip::RecordFormat::Tsv);
                benchmark::DoNotOptimize(result);
            } else {
                auto result = inspector.records(query);
                benchmark::DoNotOptimize(result);
            }
        }
        state.SetItemsProcessed(state.iterations() * static_cast<int64_t>(count));
    }
}

#define WORKLOAD_SIZES ->Arg(10)->Arg(100)->Arg(1000)
BENCHMARK_CAPTURE(BM_DipEvaluate, literals, Workload::Literal, false) WORKLOAD_SIZES;
BENCHMARK_CAPTURE(BM_DipEvaluate, expressions, Workload::Expression, false) WORKLOAD_SIZES;
BENCHMARK_CAPTURE(BM_DipEvaluate, reference_functions, Workload::Function, false) WORKLOAD_SIZES;
BENCHMARK_CAPTURE(BM_DipEvaluate, expressions_graph, Workload::Expression, true) WORKLOAD_SIZES;
#define RECORD_SIZES ->Arg(10)->Arg(100)->Arg(300)
BENCHMARK_CAPTURE(BM_DipRecords, map, false, false) RECORD_SIZES;
BENCHMARK_CAPTURE(BM_DipRecords, list, true, false) RECORD_SIZES;
BENCHMARK_CAPTURE(BM_DipRecords, map_tsv, false, true) RECORD_SIZES;
BENCHMARK_CAPTURE(BM_DipRecords, list_tsv, true, true) RECORD_SIZES;

BENCHMARK_MAIN();
