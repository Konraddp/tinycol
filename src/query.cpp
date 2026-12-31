#include <tinycol/query.hpp>
#include <cstdint>

namespace tinycol {

std::size_t count_equal(const std::vector<int64_t>& values, int64_t target) {
    std::size_t count = 0;
    for (int64_t v : values) {
        if (v == target) {
            ++count;
        }
    }
    return count;
}

std::size_t count_equal(const std::vector<std::string>& values, const std::string& target) {
    std::size_t count = 0;
    for (const auto& v : values) {
        if (v == target) {   // full string comparison for every row
            ++count;
        }
    }
    return count;
}

std::size_t count_equal(const DictionaryColumn& col, const std::string& target) {
    // Step 1: find the code for target (one pass over the small dictionary)
    bool found = false;
    uint32_t target_code = 0;
    for (std::size_t i = 0; i < col.dictionary.size(); ++i) {
        if (col.dictionary[i] == target) {
            target_code = static_cast<uint32_t>(i);
            found = true;
            break;
        }
    }
    if (!found) {
        return 0;  // value does not occur, no need to look at a single row
    }

    // Step 2: count matching codes (integer comparison only)
    std::size_t count = 0;
    for (uint32_t code : col.codes) {
        if (code == target_code) {
            ++count;
        }
    }
    return count;
}

}  // namespace tinycol