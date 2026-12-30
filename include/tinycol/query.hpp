#pragma once
#include <cstddef>
#include <string>
#include <vector>
#include <cstdint>
#include <tinycol/dictionary.hpp>

namespace tinycol {

// Counts how many values equal target by comparing every string.
std::size_t count_equal(const std::vector<std::string>& values, const std::string& target);

// Same result, but looks target up once in the dictionary and then compares codes only.
std::size_t count_equal(const DictionaryColumn& col, const std::string& target);

// Counts how many values equal target in an integer column.
std::size_t count_equal(const std::vector<int64_t>& values, int64_t target);

}  // namespace tinycol