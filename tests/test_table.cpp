#include <tinycol/csv_reader.hpp>
#include <tinycol/storage.hpp>
#include <tinycol/table.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <fstream>
#include <variant>

namespace {

const std::string kSample = std::string(TINYCOL_TEST_DATA) + "/sample.csv";

tinycol::Column int_column(const std::string& name, std::vector<int64_t> values) {
    tinycol::Column col;
    col.name = name;
    col.type = tinycol::ColumnType::Int64;
    col.values = std::move(values);
    return col;
}

}  // namespace

// ---------- Table ----------

TEST(Table, RejectsDuplicateColumnNames) {
    tinycol::Table table;
    table.add_column(int_column("a", {1, 2}));
    EXPECT_THROW(table.add_column(int_column("a", {3, 4})), std::runtime_error);
}

TEST(Table, RejectsColumnsOfDifferentLength) {
    tinycol::Table table;
    table.add_column(int_column("a", {1, 2}));
    EXPECT_THROW(table.add_column(int_column("b", {1, 2, 3})), std::runtime_error);
}

TEST(Table, UnknownColumnThrows) {
    tinycol::Table table;
    table.add_column(int_column("a", {1}));
    EXPECT_THROW(table.column("missing"), std::runtime_error);
}

// ---------- CSV reader ----------

TEST(CsvReader, DetectsColumnTypes) {
    auto table = tinycol::read_csv(kSample);
    ASSERT_EQ(table.num_columns(), 3u);
    EXPECT_EQ(table.num_rows(), 3u);
    EXPECT_EQ(table.column("fare").type, tinycol::ColumnType::Int64);
    EXPECT_EQ(table.column("payment_type").type, tinycol::ColumnType::String);
    EXPECT_EQ(table.column("passengers").type, tinycol::ColumnType::Int64);
}

TEST(CsvReader, MissingFileThrows) {
    EXPECT_THROW(tinycol::read_csv("does/not/exist.csv"), std::runtime_error);
}

// ---------- Binary file format ----------

TEST(Storage, WriteAndReadGiveIdenticalTable) {
    auto table = tinycol::read_csv(kSample);
    const auto path = (std::filesystem::temp_directory_path() / "tinycol_test.tc").string();

    tinycol::write_table(table, path);
    auto loaded = tinycol::read_table(path);
    std::filesystem::remove(path);

    ASSERT_EQ(loaded.num_columns(), table.num_columns());
    for (std::size_t i = 0; i < table.num_columns(); ++i) {
        EXPECT_EQ(loaded.columns[i].name, table.columns[i].name);
        EXPECT_EQ(loaded.columns[i].type, table.columns[i].type);
        EXPECT_TRUE(loaded.columns[i].values == table.columns[i].values)
            << "column " << table.columns[i].name;
    }
}

TEST(Storage, RejectsFilesThatAreNotTinycol) {
    // a CSV file does not start with the magic bytes "TCOL"
    EXPECT_THROW(tinycol::read_table(kSample), std::runtime_error);
}

// ---------- Backward compatibility and corrupt files ----------

namespace {

// Appends the raw bytes of a value, exactly as tinycol writes them.
template <typename T>
void put(std::string& buf, T value) {
    buf.append(reinterpret_cast<const char*>(&value), sizeof(T));
}

void put_string(std::string& buf, const std::string& s) {
    put<uint32_t>(buf, static_cast<uint32_t>(s.size()));
    buf += s;
}

std::string write_temp(const std::string& name, const std::string& bytes) {
    const auto path = (std::filesystem::temp_directory_path() / name).string();
    std::ofstream out(path, std::ios::binary);
    out << bytes;
    return path;
}

}  // namespace

TEST(Storage, ReadsVersion1Files) {
    // Hand-built version 1 file: one plain Int64 column and one dictionary column
    // with unpacked 32-bit codes. The current writer no longer produces this format.
    std::string buf = "TCOL";
    put<uint32_t>(buf, 1);  // version
    put<uint32_t>(buf, 2);  // column count
    put<uint64_t>(buf, 3);  // row count

    put_string(buf, "fare");
    put<uint8_t>(buf, 0);  // Encoding::PlainInt64
    for (int64_t v : {12, 8, 25}) put<int64_t>(buf, v);

    put_string(buf, "payment_type");
    put<uint8_t>(buf, 1);   // Encoding::DictionaryString
    put<uint32_t>(buf, 2);  // dictionary size
    put_string(buf, "Cash");
    put_string(buf, "Card");
    for (uint32_t c : {0u, 1u, 0u}) put<uint32_t>(buf, c);

    const auto path = write_temp("tinycol_v1.tc", buf);
    auto table = tinycol::read_table(path);
    std::filesystem::remove(path);

    EXPECT_EQ(table.num_rows(), 3u);
    EXPECT_EQ(std::get<std::vector<int64_t>>(table.column("fare").values),
              (std::vector<int64_t>{12, 8, 25}));
    EXPECT_EQ(std::get<std::vector<std::string>>(table.column("payment_type").values),
              (std::vector<std::string>{"Cash", "Card", "Cash"}));
}

TEST(Storage, RejectsUnknownVersion) {
    std::string buf = "TCOL";
    put<uint32_t>(buf, 99);  // a version from the future
    put<uint32_t>(buf, 0);
    put<uint64_t>(buf, 0);

    const auto path = write_temp("tinycol_v99.tc", buf);
    EXPECT_THROW(tinycol::read_table(path), std::runtime_error);
    std::filesystem::remove(path);
}

TEST(Storage, RejectsTruncatedFile) {
    std::string buf = "TCOL";
    put<uint32_t>(buf, 2);
    put<uint32_t>(buf, 1);
    put<uint64_t>(buf, 1000);  // claims 1000 rows ...
    put_string(buf, "a");
    put<uint8_t>(buf, 2);      // Encoding::PackedInt64
    // ... but base, bit width and data are missing

    const auto path = write_temp("tinycol_truncated.tc", buf);
    EXPECT_THROW(tinycol::read_table(path), std::runtime_error);
    std::filesystem::remove(path);
}