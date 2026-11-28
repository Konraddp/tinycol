#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace tinycol {

struct DictionaryColumn {
    std::vector<std::string> dictionary;  // each distinct value once
    std::vector<uint32_t> codes;          // one code per row, index into dictionary
};

DictionaryColumn dictionary_encode(const std::vector<std::string>& values);
std::vector<std::string> dictionary_decode(const DictionaryColumn& col);

}  // namespace tinycol