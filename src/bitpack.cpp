#include <tinycol/bitpack.hpp>

#include <algorithm>

namespace {

// Smallest number of bits that can represent max_value (0 for max_value == 0).
uint8_t bits_needed(uint64_t max_value) {
    uint8_t bits = 0;
    while (max_value > 0) {
        ++bits;
        max_value >>= 1;
    }
    return bits;
}

// Shared implementation for all integer types.
template <typename T>
tinycol::PackedInts pack_impl(const std::vector<T>& values) {
    tinycol::PackedInts p;
    p.count = values.size();
    if (values.empty()) {
        return p;
    }

    auto [min_it, max_it] = std::minmax_element(values.begin(), values.end());
    p.base = static_cast<int64_t>(*min_it);

    // Unsigned arithmetic so that ranges over the full int64 domain do not overflow.
    auto to_delta = [&](T v) {
        return static_cast<uint64_t>(static_cast<int64_t>(v)) - static_cast<uint64_t>(p.base);
    };
    p.bit_width = bits_needed(to_delta(*max_it));
    if (p.bit_width == 0) {
        return p;  // all values equal base, nothing to store
    }

    p.words.assign(tinycol::packed_word_count(p.count, p.bit_width), 0);
    for (std::size_t i = 0; i < p.count; ++i) {
        uint64_t delta = to_delta(values[i]);
        std::size_t bit = i * p.bit_width;  // position of this value in the bit stream
        std::size_t word = bit / 64;
        unsigned offset = bit % 64;

        p.words[word] |= delta << offset;
        if (offset + p.bit_width > 64) {
            // value crosses a word boundary: the upper bits go into the next word
            p.words[word + 1] |= delta >> (64 - offset);
        }
    }
    return p;
}

template <typename T>
std::vector<T> unpack_impl(const tinycol::PackedInts& p) {
    std::vector<T> out(p.count, static_cast<T>(p.base));
    if (p.bit_width == 0) {
        return out;
    }

    const uint64_t mask = p.bit_width == 64 ? ~uint64_t{0} : (uint64_t{1} << p.bit_width) - 1;
    for (std::size_t i = 0; i < p.count; ++i) {
        std::size_t bit = i * p.bit_width;
        std::size_t word = bit / 64;
        unsigned offset = bit % 64;

        uint64_t delta = p.words[word] >> offset;
        if (offset + p.bit_width > 64) {
            delta |= p.words[word + 1] << (64 - offset);
        }
        delta &= mask;

        out[i] = static_cast<T>(static_cast<int64_t>(static_cast<uint64_t>(p.base) + delta));
    }
    return out;
}

}  // namespace

namespace tinycol {

std::size_t packed_word_count(std::size_t count, uint8_t bit_width) {
    return (count * bit_width + 63) / 64;  // round up to whole words
}

PackedInts pack(const std::vector<int64_t>& values) { return pack_impl(values); }
PackedInts pack(const std::vector<uint32_t>& values) { return pack_impl(values); }

std::vector<int64_t> unpack_int64(const PackedInts& packed) { return unpack_impl<int64_t>(packed); }
std::vector<uint32_t> unpack_uint32(const PackedInts& packed) { return unpack_impl<uint32_t>(packed); }

}  // namespace tinycol