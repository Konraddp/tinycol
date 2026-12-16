#include <tinycol/bitpack.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <vector>

using tinycol::pack;
using tinycol::unpack_int64;
using tinycol::unpack_uint32;

TEST(BitPack, EmptyInput) {
    std::vector<int64_t> values;
    auto packed = pack(values);
    EXPECT_EQ(packed.count, 0u);
    EXPECT_TRUE(packed.words.empty());
    EXPECT_TRUE(unpack_int64(packed).empty());
}

TEST(BitPack, AllEqualValuesNeedZeroBits) {
    std::vector<int64_t> values(1000, 42);
    auto packed = pack(values);
    EXPECT_EQ(static_cast<int>(packed.bit_width), 0);
    EXPECT_EQ(packed.base, 42);
    EXPECT_TRUE(packed.words.empty());
    EXPECT_EQ(unpack_int64(packed), values);
}

TEST(BitPack, UsesFrameOfReference) {
    std::vector<int64_t> values = {12, 8, 25};
    auto packed = pack(values);
    EXPECT_EQ(packed.base, 8);
    EXPECT_EQ(static_cast<int>(packed.bit_width), 5);  // 25 - 8 = 17 needs 5 bits
    EXPECT_EQ(unpack_int64(packed), values);
}

TEST(BitPack, ValuesCrossWordBoundaries) {
    // 3 bits per value: the value at index 21 occupies bits 63-65,
    // so it is split across word 0 and word 1.
    std::vector<int64_t> values;
    for (int i = 0; i < 1000; ++i) {
        values.push_back(1 + i % 6);
    }
    auto packed = pack(values);
    EXPECT_EQ(static_cast<int>(packed.bit_width), 3);
    EXPECT_EQ(packed.words.size(), tinycol::packed_word_count(1000, 3));
    EXPECT_EQ(unpack_int64(packed), values);
}

TEST(BitPack, RoundTripForEveryBitWidth) {
    for (int width = 1; width <= 62; ++width) {
        const int64_t max_delta = (int64_t{1} << width) - 1;
        std::vector<int64_t> values;
        for (int64_t i = 0; i < 200; ++i) {
            values.push_back((i * 7919) % (max_delta + 1));
        }
        values.push_back(max_delta);  // forces exactly this width
        values.push_back(0);

        auto packed = pack(values);
        ASSERT_EQ(static_cast<int>(packed.bit_width), width);
        ASSERT_EQ(unpack_int64(packed), values) << "failed at width " << width;
    }
}

TEST(BitPack, NegativeValues) {
    std::vector<int64_t> values = {-5, 0, 7, -100, 42};
    auto packed = pack(values);
    EXPECT_EQ(packed.base, -100);
    EXPECT_EQ(unpack_int64(packed), values);
}

TEST(BitPack, FullInt64Range) {
    std::vector<int64_t> values = {
        std::numeric_limits<int64_t>::min(), 0, std::numeric_limits<int64_t>::max()};
    auto packed = pack(values);
    EXPECT_EQ(static_cast<int>(packed.bit_width), 64);
    EXPECT_EQ(unpack_int64(packed), values);
}

TEST(BitPack, DictionaryCodes) {
    std::vector<uint32_t> codes = {0, 1, 0, 4, 2, 3, 0};
    auto packed = pack(codes);
    EXPECT_EQ(static_cast<int>(packed.bit_width), 3);
    EXPECT_EQ(unpack_uint32(packed), codes);
}