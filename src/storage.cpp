#include <tinycol/storage.hpp>
#include <tinycol/bitpack.hpp>
#include <tinycol/dictionary.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {

constexpr char kMagic[4] = {'T', 'C', 'O', 'L'};
constexpr uint32_t kVersion = 2;         // version written by this code
constexpr uint32_t kOldestVersion = 1;   // oldest version that can still be read

// Stored as one byte per column, so the numbers must never change.
enum class Encoding : uint8_t {
    PlainInt64 = 0,        // v1: raw 64-bit integers
    DictionaryString = 1,  // v1: dictionary + raw 32-bit codes
    PackedInt64 = 2,       // v2: bit-packed integers (frame of reference)
    PackedDictionary = 3,  // v2: dictionary + bit-packed codes
};

// ---------- writing ----------

template <typename T>
void write_value(std::ofstream& out, T value) {
    out.write(reinterpret_cast<const char*>(&value), sizeof(T));
}

template <typename T>
void write_array(std::ofstream& out, const std::vector<T>& v) {
    out.write(reinterpret_cast<const char*>(v.data()),
              static_cast<std::streamsize>(v.size() * sizeof(T)));
}

void write_string(std::ofstream& out, const std::string& s) {
    write_value<uint32_t>(out, static_cast<uint32_t>(s.size()));
    out.write(s.data(), static_cast<std::streamsize>(s.size()));
}

// The value count is not stored here: it is the table's row count.
void write_packed(std::ofstream& out, const tinycol::PackedInts& p) {
    write_value<int64_t>(out, p.base);
    write_value<uint8_t>(out, p.bit_width);
    write_array(out, p.words);
}

// ---------- reading ----------

void read_bytes(std::ifstream& in, char* dst, std::size_t n) {
    if (n == 0) return;
    in.read(dst, static_cast<std::streamsize>(n));
    if (!in) {
        throw std::runtime_error("Unexpected end of file");
    }
}

template <typename T>
T read_value(std::ifstream& in) {
    T value;
    read_bytes(in, reinterpret_cast<char*>(&value), sizeof(T));
    return value;
}

template <typename T>
std::vector<T> read_array(std::ifstream& in, std::size_t count) {
    std::vector<T> v(count);
    read_bytes(in, reinterpret_cast<char*>(v.data()), count * sizeof(T));
    return v;
}

std::string read_string(std::ifstream& in) {
    auto len = read_value<uint32_t>(in);
    std::string s(len, '\0');
    read_bytes(in, s.data(), len);
    return s;
}

tinycol::PackedInts read_packed(std::ifstream& in, std::size_t count) {
    tinycol::PackedInts p;
    p.count = count;
    p.base = read_value<int64_t>(in);
    p.bit_width = read_value<uint8_t>(in);
    if (p.bit_width > 64) {
        throw std::runtime_error("Invalid bit width: " + std::to_string(p.bit_width));
    }
    p.words = read_array<uint64_t>(in, tinycol::packed_word_count(count, p.bit_width));
    return p;
}

std::vector<std::string> read_dictionary(std::ifstream& in) {
    auto size = read_value<uint32_t>(in);
    std::vector<std::string> dictionary;
    dictionary.reserve(size);
    for (uint32_t i = 0; i < size; ++i) {
        dictionary.push_back(read_string(in));
    }
    return dictionary;
}

}  // namespace

namespace tinycol {

void write_table(const Table& table, const std::string& path) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Cannot open file for writing: " + path);
    }

    // Header
    out.write(kMagic, sizeof(kMagic));
    write_value<uint32_t>(out, kVersion);
    write_value<uint32_t>(out, static_cast<uint32_t>(table.num_columns()));
    write_value<uint64_t>(out, static_cast<uint64_t>(table.num_rows()));

    // Columns
    for (const auto& col : table.columns) {
        write_string(out, col.name);

        if (col.type == ColumnType::Int64) {
            write_value(out, Encoding::PackedInt64);
            write_packed(out, pack(std::get<std::vector<int64_t>>(col.values)));
        } else {
            write_value(out, Encoding::PackedDictionary);
            DictionaryColumn dict =
                dictionary_encode(std::get<std::vector<std::string>>(col.values));
            write_value<uint32_t>(out, static_cast<uint32_t>(dict.dictionary.size()));
            for (const auto& s : dict.dictionary) {
                write_string(out, s);
            }
            write_packed(out, pack(dict.codes));
        }
    }

    if (!out) {
        throw std::runtime_error("Error while writing: " + path);
    }
}

Table read_table(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Cannot open file: " + path);
    }

    // Header
    char magic[4];
    read_bytes(in, magic, sizeof(magic));
    if (std::memcmp(magic, kMagic, sizeof(kMagic)) != 0) {
        throw std::runtime_error("Not a tinycol file: " + path);
    }
    auto version = read_value<uint32_t>(in);
    if (version < kOldestVersion || version > kVersion) {
        throw std::runtime_error("Unsupported file version: " + std::to_string(version));
    }
    auto num_columns = read_value<uint32_t>(in);
    auto num_rows = static_cast<std::size_t>(read_value<uint64_t>(in));

    // Columns
    Table table;
    for (uint32_t c = 0; c < num_columns; ++c) {
        Column col;
        col.name = read_string(in);
        auto encoding = read_value<Encoding>(in);

        switch (encoding) {
            case Encoding::PlainInt64:
                col.type = ColumnType::Int64;
                col.values = read_array<int64_t>(in, num_rows);
                break;

            case Encoding::DictionaryString: {
                DictionaryColumn dict;
                dict.dictionary = read_dictionary(in);
                dict.codes = read_array<uint32_t>(in, num_rows);
                col.type = ColumnType::String;
                col.values = dictionary_decode(dict);
                break;
            }

            case Encoding::PackedInt64:
                col.type = ColumnType::Int64;
                col.values = unpack_int64(read_packed(in, num_rows));
                break;

            case Encoding::PackedDictionary: {
                DictionaryColumn dict;
                dict.dictionary = read_dictionary(in);
                dict.codes = unpack_uint32(read_packed(in, num_rows));
                col.type = ColumnType::String;
                col.values = dictionary_decode(dict);
                break;
            }

            default:
                throw std::runtime_error("Unknown encoding in column '" + col.name + "'");
        }
        table.add_column(std::move(col));
    }
    return table;
}

}  // namespace tinycol