#include <tinycol/dictionary.hpp>
#include <tinycol/query.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

TEST(Dictionary, CodesFollowFirstAppearance) {
    std::vector<std::string> values = {"Cash", "Card", "Cash", "Cash", "Card"};
    auto dict = tinycol::dictionary_encode(values);
    EXPECT_EQ(dict.dictionary, (std::vector<std::string>{"Cash", "Card"}));
    EXPECT_EQ(dict.codes, (std::vector<uint32_t>{0, 1, 0, 0, 1}));
}

TEST(Dictionary, RoundTrip) {
    std::vector<std::string> values = {"a", "b", "c", "a", "c", "c"};
    auto dict = tinycol::dictionary_encode(values);
    EXPECT_EQ(tinycol::dictionary_decode(dict), values);
}

TEST(Dictionary, EmptyInput) {
    auto dict = tinycol::dictionary_encode({});
    EXPECT_TRUE(dict.dictionary.empty());
    EXPECT_TRUE(dict.codes.empty());
}

TEST(Dictionary, EmptyStringIsAValue) {
    std::vector<std::string> values = {"", "a", ""};
    auto dict = tinycol::dictionary_encode(values);
    EXPECT_EQ(dict.dictionary, (std::vector<std::string>{"", "a"}));
    EXPECT_EQ(tinycol::dictionary_decode(dict), values);
}

TEST(Dictionary, DecodeRejectsInvalidCode) {
    tinycol::DictionaryColumn col;
    col.dictionary = {"a"};
    col.codes = {0, 1};  // code 1 does not exist
    EXPECT_THROW(tinycol::dictionary_decode(col), std::runtime_error);
}

TEST(Query, StringsAndCodesGiveSameCount) {
    std::vector<std::string> values = {"Cash", "Card", "Cash", "Mobile", "Cash"};
    auto dict = tinycol::dictionary_encode(values);
    for (const std::string target : {"Cash", "Card", "Mobile", "Visa"}) {
        EXPECT_EQ(tinycol::count_equal(values, target), tinycol::count_equal(dict, target))
            << "target " << target;
    }
}

TEST(Query, UnknownValueGivesZero) {
    auto dict = tinycol::dictionary_encode({"Cash", "Card"});
    EXPECT_EQ(tinycol::count_equal(dict, "Visa"), 0u);
}

TEST(Query, CountEqualOnIntegers) {
    std::vector<int64_t> values = {1, 3, 1, -2, 1};
    EXPECT_EQ(tinycol::count_equal(values, 1), 3u);
    EXPECT_EQ(tinycol::count_equal(values, -2), 1u);
    EXPECT_EQ(tinycol::count_equal(values, 7), 0u);
}