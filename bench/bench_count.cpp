#include <tinycol/csv_reader.hpp>
#include <tinycol/dictionary.hpp>
#include <tinycol/query.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>
#include <variant>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

double ms_since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// Runs fn several times and returns the fastest run in milliseconds.
// The fastest run is the most stable measure: slower runs are usually
// disturbed by other processes, not by the code itself.
template <typename Fn>
double best_of(int runs, Fn fn) {
    double best = 1e300;
    for (int i = 0; i < runs; ++i) {
        auto start = Clock::now();
        fn();
        best = std::min(best, ms_since(start));
    }
    return best;
}

// Approximate memory used by a vector of strings: the string objects
// themselves plus heap memory for strings too long for the inline buffer.
std::size_t string_bytes(const std::vector<std::string>& v) {
    std::size_t bytes = v.size() * sizeof(std::string);
    for (const auto& s : v) {
        if (s.capacity() > 22) {  // libc++ keeps up to 22 chars inline
            bytes += s.capacity() + 1;
        }
    }
    return bytes;
}

std::size_t dictionary_bytes(const tinycol::DictionaryColumn& d) {
    return string_bytes(d.dictionary) + d.codes.size() * sizeof(uint32_t);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string path = argc > 1 ? argv[1] : "data/trips.csv";
    const std::string target = "Cash";
    const int runs = 10;

    try {
        // 1. Load CSV
        auto start = Clock::now();
        tinycol::Table table = tinycol::read_csv(path);
        double load_ms = ms_since(start);

        const auto& col = table.column("payment_type");
        const auto& strings = std::get<std::vector<std::string>>(col.values);

        // 2. Dictionary encode
        start = Clock::now();
        tinycol::DictionaryColumn dict = tinycol::dictionary_encode(strings);
        double encode_ms = ms_since(start);

        // 3. Benchmark both query versions
        std::size_t count_strings = 0;
        std::size_t count_codes = 0;

        double strings_ms = best_of(runs, [&] {
            count_strings = tinycol::count_equal(strings, target);
        });
        double codes_ms = best_of(runs, [&] {
            count_codes = tinycol::count_equal(dict, target);
        });

        // 4. Report
        std::cout << "rows:             " << table.num_rows() << "\n"
                  << "distinct values:  " << dict.dictionary.size() << "\n"
                  << "load CSV:         " << load_ms << " ms\n"
                  << "dictionary encode:" << " " << encode_ms << " ms\n\n"
                  << "memory strings:   " << string_bytes(strings) / (1024 * 1024) << " MB\n"
                  << "memory dictionary:" << " " << dictionary_bytes(dict) / (1024 * 1024) << " MB\n\n"
                  << "count '" << target << "' (strings): " << strings_ms << " ms  -> " << count_strings << "\n"
                  << "count '" << target << "' (codes):   " << codes_ms << " ms  -> " << count_codes << "\n"
                  << "speedup:          " << strings_ms / codes_ms << "x\n";

        if (count_strings != count_codes) {
            std::cerr << "error: results differ!\n";
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}