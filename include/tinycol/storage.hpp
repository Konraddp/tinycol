#pragma once
#include <string>
#include <tinycol/table.hpp>

namespace tinycol {

// Writes a table in tinycol's binary format. String columns are dictionary encoded.
void write_table(const Table& table, const std::string& path);

// Reads a table written by write_table. Throws std::runtime_error on invalid files.
Table read_table(const std::string& path);

}  // namespace tinycol