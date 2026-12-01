#include <tinycol/csv_reader.hpp>
#include <tinycol/dictionary.hpp>
#include <tinycol/bitpack.hpp>
#include <tinycol/query.hpp>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>
#include <variant>
#include <vector>

int main() {
    try {
        tinycol::Table table = tinycol::read_csv("tests/data/sample.csv");

        // Overview of all columns
        for (const auto& col : table.columns) {
            std::cout << col.name << ": "
                      << (col.type == tinycol::ColumnType::Int64 ? "Int64" : "String")
                      << ", " << col.size() << " values\n";
        }

        // Dictionary encoding test on a string column
        const auto& col = table.column("payment_type");
        const auto& strings = std::get<std::vector<std::string>>(col.values);
        tinycol::DictionaryColumn dict = tinycol::dictionary_encode(strings);

        std::cout << "dictionary:";
        for (const auto& s : dict.dictionary) std::cout << " " << s;
        std::cout << "\ncodes:";
        for (uint32_t c : dict.codes) std::cout << " " << c;
        std::cout << "\n";

        // Round trip: decoding must give back the original values
        bool ok = tinycol::dictionary_decode(dict) == strings;
        std::cout << "round trip: " << (ok ? "OK" : "FAILED") << "\n";

        // Query test: both versions must return the same count
        std::cout << "count Cash (strings): " << tinycol::count_equal(strings, "Cash") << "\n";
        std::cout << "count Cash (codes):   " << tinycol::count_equal(dict, "Cash") << "\n";
        std::cout << "count Visa (codes):   " << tinycol::count_equal(dict, "Visa") << "\n";

        // Bit-packing test on an integer column
        const auto& fare = std::get<std::vector<int64_t>>(table.column("fare").values);
        tinycol::PackedInts packed = tinycol::pack(fare);
        std::cout << "fare packed: base " << packed.base
                  << ", " << static_cast<int>(packed.bit_width) << " bits, "
                  << packed.words.size() << " words\n";
        std::cout << "fare round trip: "
                  << (tinycol::unpack_int64(packed) == fare ? "OK" : "FAILED") << "\n";

    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}