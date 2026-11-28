#include <tinycol/csv_reader.hpp>
#include <exception>
#include <iostream>

int main() {
    try {
        tinycol::Table table = tinycol::read_csv("tests/data/sample.csv");
        for (const auto& col : table.columns) {
            std::cout << col.name << ": "
                      << (col.type == tinycol::ColumnType::Int64 ? "Int64" : "String")
                      << ", " << col.size() << " values\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}