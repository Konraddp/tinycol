#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tinycol {

// Integers stored with as few bits as possible.
// Each value is stored as (value - base) using bit_width bits.
struct PackedInts {
    int64_t base = 0;             // frame of reference: the smallest value
    uint8_t bit_width = 0;        // bits per value (0 if all values are equal)
    std::size_t count = 0;        // number of values
    std::vector<uint64_t> words;  // the packed bits
};

PackedInts pack(const std::vector<int64_t>& values);
PackedInts pack(const std::vector<uint32_t>& values);

std::vector<int64_t> unpack_int64(const PackedInts& packed);
std::vector<uint32_t> unpack_uint32(const PackedInts& packed);

// Number of 64-bit words needed for count values of bit_width bits each.
std::size_t packed_word_count(std::size_t count, uint8_t bit_width);

}  // namespace tinycol