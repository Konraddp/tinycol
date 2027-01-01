# tinycol

[![CI](https://github.com/Konraddp/tinycol/actions/workflows/ci.yml/badge.svg)](https://github.com/Konraddp/tinycol/actions/workflows/ci.yml)

A small columnar storage engine in C++20. It loads CSV data into typed columns,
compresses them with dictionary encoding and bit-packing, stores tables in its
own binary format, and runs filters directly on the compressed codes, without
decoding the strings.

I built this to understand from the inside how columnar formats like Parquet
or DuckDB make analytical queries fast. My master's thesis deals with
dictionary-compressed pages on byte-addressable memory; tinycol is a
standalone project to explore the same ideas end to end.

## Results

Synthetic dataset, 10 million rows, three columns, string column with 5 distinct
values (`scripts/generate_data.py`, fixed seed). Best of 10 runs, Release build,
Apple Clang 16 on an Apple M1 Pro.

| | |
|---|---|
| Filter on dictionary codes vs. strings | **36x faster** |
| File size vs. CSV | **7.5x smaller** |
| Load time vs. CSV | **40x faster** |

### Filtering on dictionary codes

| | Plain strings | Dictionary encoded | |
|---|---|---|---|
| Memory for one column | 228 MB | 38 MB | **6x smaller** |
| Filter `payment_type = 'Cash'` (count) | 49.5 ms | 1.37 ms | **36x faster** |

Both versions return the same result (2,000,129 matching rows).

Why it is faster:

- **Less data to read.** Each row is a 4-byte code instead of a 24-byte string
  object, so the scan touches 38 MB instead of 228 MB.
- **Simpler comparisons.** The filter value is looked up once in the dictionary.
  After that, every row is a single integer comparison, which the compiler can
  vectorize (SIMD). A string comparison has to check length and characters.
- **Early exit.** If the filter value is not in the dictionary, the result is 0
  without scanning a single row.

### Binary file format vs. CSV

| | CSV | tinycol (plain) | tinycol (bit-packed) |
|---|---|---|---|
| File size | 125 MB | 191 MB | **16.7 MB** (7.5x smaller than CSV) |
| Load 10M rows | 4,189 ms | 154 ms | **104 ms** (40x faster than CSV) |

Loading CSV means splitting and parsing 30 million text cells. The tinycol file
stores numbers in binary, so no parsing is needed. Loading a table and writing
it back gives an identical table (verified in the benchmark).

With bit-packing, each value uses only as many bits as the column's range
requires (e.g. 3 bits for 1–6 passengers instead of 64). Bit-packing made
loading *faster*, not slower: unpacking costs a few shift and mask operations
per value, which is cheaper than moving 11x more bytes through memory.
The bottleneck is data volume, not computation.

## How it works

```
data.csv ──read_csv──▶ Table ──write_table──▶ data.tc ──read_table──▶ Table
                         │
                         └──dictionary_encode──▶ DictionaryColumn ──count_equal("Cash")
```

**Columnar layout.** A `Table` stores each column as one contiguous vector
instead of storing rows. A query that needs one column only reads that column.

**Type detection.** While loading a CSV, every column is checked: if all values
parse as 64-bit integers it becomes an `Int64` column, otherwise a `String` column.

**Dictionary encoding.** Each distinct string is stored once; rows store
a code pointing into the dictionary:

```
values:     ["Cash", "Card", "Cash", "Cash", "Card"]
dictionary: ["Cash", "Card"]
codes:      [0, 1, 0, 0, 1]
```

**Bit-packing with frame of reference.** Each integer is stored as its distance
from the column's minimum, using just enough bits for the largest distance.
Values are written back to back into 64-bit words, crossing word boundaries
where needed. Dictionary codes are packed the same way.

```
passengers: [3, 1, 6, 2]   min 1, max distance 5 → 3 bits per value
stored:     [2, 0, 5, 1]   4 values x 3 bits = 12 bits instead of 256
```

**File format.** A small header followed by one block per column:

```
header   magic "TCOL" | version | column count | row count
column   name | encoding (1 byte)
         Int64:      base (8 bytes) | bit width (1 byte) | bit-packed values
         Dictionary: dictionary size | entries (length + bytes) | bit-packed codes
```

The magic number rejects files that are not tinycol files. The version field
lets the format evolve: the reader still accepts version 1 files, which stored
values unpacked.

## Build and run

Requires CMake 3.20+ and a C++20 compiler.

```bash
cmake -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
ctest --test-dir build-release --output-on-failure   # 33 unit tests

# generate 10M rows of test data (~125 MB, not checked in)
mkdir -p data
python3 scripts/generate_data.py 10000000

./build-release/bench_count     # filter on strings vs. dictionary codes
./build-release/bench_storage   # load from CSV vs. binary format
```

## Usage

```bash
./build-release/tinycol import data/trips.csv data/trips.tc   # convert CSV to the tinycol format
./build-release/tinycol info data/trips.tc                    # rows, columns and types
./build-release/tinycol count data/trips.tc payment_type Cash # rows where a string column equals a value
./build-release/tinycol count data/trips.tc passengers 1      # rows where an integer column equals a value
./build-release/tinycol --help                                # list all commands
```

`count` works on string columns (using dictionary codes) and on integer columns.

## Project structure

```
include/tinycol/   public headers (table, csv_reader, dictionary, bitpack, query, storage)
src/               library implementation
apps/              command-line program
bench/             benchmarks
tests/             unit tests (GoogleTest) and sample data
scripts/           test data generator
```

## Design decisions

- **`std::variant` for column values.** A column holds either a vector of
  integers or a vector of strings, never both. The variant makes this explicit
  and lets all columns live in one `std::vector<Column>`.
- **Validation at the boundary.** `Table::add_column` rejects duplicate names
  and columns of the wrong length, so every `Table` is consistent by
  construction. The CSV reader reports errors with file and line number, the
  file reader rejects unknown files, versions, encodings and bit widths.
- **Versioned file format.** Each column stores its encoding, and the header
  stores the format version. New encodings can be added without breaking old
  files.
- **Move semantics.** Values are moved, not copied, from the CSV buffers into
  columns and into the table.

## Limitations

- CSV parsing is simple: no quoted fields containing commas.
- Empty values are not treated as NULL. An empty field in a numeric column
  turns the whole column into a string column.
- Dictionary columns are decoded back to strings when a file is loaded.
  Keeping the codes in memory would make loading and querying faster.
- One outlier widens the bit width of a whole column. Splitting columns into
  chunks with their own base and width would limit this.
- The file format assumes a little-endian machine (true for x86 and ARM).
- Benchmarks use synthetic, uniformly distributed data and a single query type.

## Roadmap

- [x] Own binary file format, so data is parsed from CSV only once
- [x] Bit-packing for integer columns and dictionary codes
- [x] Unit tests (GoogleTest, 33 tests, run with ctest)
- [x] CI (GitHub Actions, Ubuntu/GCC and macOS/Clang, warnings as errors)
- [x] Command-line interface (`import`, `info`, `count`)
- [x] `count` on integer columns
- [ ] Keep dictionary codes in memory after loading
- [ ] Chunks with per-chunk bit width and min/max statistics to skip data
- [ ] Run-length encoding for sorted or repetitive integer columns