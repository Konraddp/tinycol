#include <tinycol/csv_reader.hpp>
#include <tinycol/storage.hpp>

#include <chrono>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <cstdint>

namespace {

using Clock = std::chrono::steady_clock;

double ms_since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

double mb(std::uintmax_t bytes) {
    return static_cast<double>(bytes) / (1024.0 * 1024.0);
}

bool same_table(const tinycol::Table& a, const tinycol::Table& b) {
    if (a.num_columns() != b.num_columns()) return false;
    for (std::size_t i = 0; i < a.num_columns(); ++i) {
        const auto& x = a.columns[i];
        const auto& y = b.columns[i];
        if (x.name != y.name || x.type != y.type || x.values != y.values) return false;
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string csv_path = argc > 1 ? argv[1] : "data/trips.csv";
    const std::string bin_path = "data/trips.tc";

    try {
        auto start = Clock::now();
        tinycol::Table from_csv = tinycol::read_csv(csv_path);
        double csv_ms = ms_since(start);

        start = Clock::now();
        tinycol::write_table(from_csv, bin_path);
        double write_ms = ms_since(start);

        start = Clock::now();
        tinycol::Table from_bin = tinycol::read_table(bin_path);
        double bin_ms = ms_since(start);

        std::cout << "rows:            " << from_csv.num_rows() << "\n"
                  << "CSV file:        " << mb(std::filesystem::file_size(csv_path)) << " MB\n"
                  << "tinycol file:    " << mb(std::filesystem::file_size(bin_path)) << " MB\n\n"
                  << "load from CSV:   " << csv_ms << " ms\n"
                  << "write tinycol:   " << write_ms << " ms\n"
                  << "load tinycol:    " << bin_ms << " ms\n"
                  << "speedup (load):  " << csv_ms / bin_ms << "x\n"
                  << "round trip:      " << (same_table(from_csv, from_bin) ? "OK" : "FAILED") << "\n";
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}