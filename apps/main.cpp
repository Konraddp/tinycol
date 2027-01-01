#include <tinycol/csv_reader.hpp>
#include <tinycol/dictionary.hpp>
#include <tinycol/query.hpp>
#include <tinycol/storage.hpp>

#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>
#include <charconv>
#include <cstdint>
#include <system_error>

namespace {

void print_usage(std::ostream& out) {
    out << "usage:\n"
           "  tinycol import <input.csv> <output.tc>    convert a CSV file to the tinycol format\n"
           "  tinycol info   <file.tc>                  show rows, columns and types\n"
           "  tinycol count  <file.tc> <column> <value> count rows where column equals value\n"
           "  tinycol --help                            show this help\n";
}

int cmd_import(const std::string& csv_path, const std::string& tc_path) {
    tinycol::Table table = tinycol::read_csv(csv_path);
    tinycol::write_table(table, tc_path);
    std::cout << "imported " << table.num_rows() << " rows and " << table.num_columns()
              << " columns into " << tc_path << "\n";
    return 0;
}

int cmd_info(const std::string& tc_path) {
    tinycol::Table table = tinycol::read_table(tc_path);
    std::cout << table.num_rows() << " rows, " << table.num_columns() << " columns\n";
    for (const auto& col : table.columns) {
        std::cout << "  " << col.name << ": "
                  << (col.type == tinycol::ColumnType::Int64 ? "Int64" : "String") << "\n";
    }
    return 0;
}

// Parses the whole string as a 64-bit integer; "12abc" or "" are rejected.
int64_t parse_int(const std::string& s) {
    int64_t value = 0;
    const char* end = s.data() + s.size();
    auto [ptr, ec] = std::from_chars(s.data(), end, value);
    if (s.empty() || ec != std::errc{} || ptr != end) {
        throw std::runtime_error("not an integer: " + s);
    }
    return value;
}

int cmd_count(const std::string& tc_path, const std::string& column, const std::string& value) {
    tinycol::Table table = tinycol::read_table(tc_path);
    const auto& col = table.column(column);
    if (col.type == tinycol::ColumnType::String) {
        const auto& strings = std::get<std::vector<std::string>>(col.values);
        std::cout << tinycol::count_equal(tinycol::dictionary_encode(strings), value) << "\n";
    } else {
        const auto& ints = std::get<std::vector<int64_t>>(col.values);
        std::cout << tinycol::count_equal(ints, parse_int(value)) << "\n";
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    // argv[0] is the program name, the actual arguments start at argv[1]
    const std::vector<std::string> args(argv + 1, argv + argc);

    try {
        if (args.size() == 1 && (args[0] == "--help" || args[0] == "-h")) {
            print_usage(std::cout);
            return 0;
        }
        if (args.size() == 3 && args[0] == "import") return cmd_import(args[1], args[2]);
        if (args.size() == 2 && args[0] == "info") return cmd_info(args[1]);
        if (args.size() == 4 && args[0] == "count") return cmd_count(args[1], args[2], args[3]);

        print_usage(std::cerr);
        return 2;  // conventional exit code for wrong usage
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}