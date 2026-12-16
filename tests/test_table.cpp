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