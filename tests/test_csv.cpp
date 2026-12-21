#include <tinycol/csv_reader.hpp>

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace {

// Writes content to a temporary CSV file and deletes it again when the test ends.
class TempCsv {
public:
    explicit TempCsv(const std::string& content) {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        path_ = std::filesystem::temp_directory_path() /
                (std::string("tinycol_") + info->name() + ".csv");
        std::ofstream out(path_, std::ios::binary);  // binary: keep \r\n exactly as written
        out << content;
    }
    ~TempCsv() { std::filesystem::remove(path_); }

    std::string path() const { return path_.string(); }

private:
    std::filesystem::path path_;
};

const std::vector<std::string>& strings(const tinycol::Column& col) {
    return std::get<std::vector<std::string>>(col.values);
}

}  // namespace

TEST(CsvEdgeCases, WrongFieldCountReportsLineNumber) {
    TempCsv csv("a,b\n1,2\n3\n");  // line 3 has only one field
    try {
        tinycol::read_csv(csv.path());
        FAIL() << "expected an exception";
    } catch (const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find(":3:"), std::string::npos) << e.what();
    }
}

TEST(CsvEdgeCases, HandlesWindowsLineEndings) {
    TempCsv csv("a,b\r\n1,x\r\n2,y\r\n");
    auto table = tinycol::read_csv(csv.path());
    EXPECT_TRUE(table.has_column("b"));  // not "b\r"
    EXPECT_EQ(table.column("a").type, tinycol::ColumnType::Int64);
    EXPECT_EQ(strings(table.column("b")), (std::vector<std::string>{"x", "y"}));
}

TEST(CsvEdgeCases, KeepsTrailingEmptyField) {
    TempCsv csv("a,b\n1,\n2,y\n");
    auto table = tinycol::read_csv(csv.path());
    EXPECT_EQ(table.num_rows(), 2u);
    EXPECT_EQ(strings(table.column("b")), (std::vector<std::string>{"", "y"}));
}

TEST(CsvEdgeCases, SkipsEmptyLines) {
    TempCsv csv("a\n1\n\n2\n\n");
    auto table = tinycol::read_csv(csv.path());
    EXPECT_EQ(table.num_rows(), 2u);
}

TEST(CsvEdgeCases, EmptyFileThrows) {
    TempCsv csv("");
    EXPECT_THROW(tinycol::read_csv(csv.path()), std::runtime_error);
}

TEST(CsvEdgeCases, MixedColumnBecomesString) {
    TempCsv csv("a\n1\nx\n");
    auto table = tinycol::read_csv(csv.path());
    EXPECT_EQ(table.column("a").type, tinycol::ColumnType::String);
}

TEST(CsvEdgeCases, NegativeNumbersAreIntegers) {
    TempCsv csv("a\n-5\n3\n");
    auto table = tinycol::read_csv(csv.path());
    EXPECT_EQ(table.column("a").type, tinycol::ColumnType::Int64);
}