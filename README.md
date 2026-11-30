# tinycol

A small columnar storage engine in C++20. It loads CSV data into typed columns,
compresses string columns with dictionary encoding, and runs filters directly
on the compressed codes, without decoding the strings.

I built this to understand from the inside how columnar formats like Parquet
or DuckDB make analytical queries fast. My master's thesis deals with
dictionary-compressed pages on byte-addressable memory; tinycol is a
standalone project to explore the same ideas end to end.

## Results

Synthetic dataset, 10 million rows, string column with 5 distinct values
(`scripts/generate_data.py`, fixed seed):

| | Plain strings | Dictionary encoded | |
|---|---|---|---|
| Memory for one column | 228 MB | 38 MB | **6x smaller** |
| Filter `payment_type = 'Cash'` (count) | 49.5 ms | 1.37 ms | **36x faster** |

Both versions return the same result (2,000,129 matching rows).
Best of 10 runs, Release build, Apple Clang 16 on an Apple Silicon Mac (M1 Pro chip).

### Why it is faster

- **Less data to read.** Each row is a 4-byte code instead of a 24-byte string
  object, so the scan touches 38 MB instead of 228 MB.
- **Simpler comparisons.** The filter value is looked up once in the dictionary.
  After that, every row is a single integer comparison, which the compiler can
  vectorize (SIMD). A string comparison has to check length and characters.
- **Early exit.** If the filter value is not in the dictionary, the result is 0
  without scanning a single row.

## How it works

```
data.csv ──read_csv──▶ Table (typed columns) ──dictionary_encode──▶ DictionaryColumn
                                                                          │
                                           count_equal(column, "Cash") ◀──┘
```

**Columnar layout.** A `Table` stores each column as one contiguous vector
instead of storing rows. A query that needs one column only reads that column.

**Type detection.** While loading, every column is checked: if all values parse
as 64-bit integers it becomes an `Int64` column, otherwise a `String` column.

**Dictionary encoding.** Each distinct string is stored once; rows store
a code pointing into the dictionary:

```
values:     ["Cash", "Card", "Cash", "Cash", "Card"]
dictionary: ["Cash", "Card"]
codes:      [0, 1, 0, 0, 1]
```

## Build and run

Requires CMake 3.20+ and a C++20 compiler.

```bash
cmake -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release

# generate 10M rows of test data (~200 MB, not checked in)
mkdir -p data
python3 scripts/generate_data.py 10000000

./build-release/bench_count
```

## Project structure

```
include/tinycol/   public headers (table, csv_reader, dictionary, query)
src/               library implementation
apps/              command-line program
bench/             benchmarks
scripts/           test data generator
```

## Design decisions

- **`std::variant` for column values.** A column holds either a vector of
  integers or a vector of strings, never both. The variant makes this explicit
  and lets all columns live in one `std::vector<Column>`.
- **Validation at the boundary.** `Table::add_column` rejects duplicate names
  and columns of the wrong length, so every `Table` is consistent by
  construction. The CSV reader reports errors with file and line number.
- **Move semantics.** Values are moved, not copied, from the CSV buffers into
  columns and into the table.

## Limitations

- CSV parsing is simple: no quoted fields containing commas.
- Empty values are not treated as NULL. An empty field in a numeric column
  turns the whole column into a string column.
- Benchmarks use synthetic, uniformly distributed data and a single query type.

## Roadmap

- [ ] Own binary file format, so data is parsed from CSV only once
- [ ] Bit-packing for dictionary codes (3 bits instead of 32 for 5 distinct values)
- [ ] Run-length encoding for sorted or repetitive integer columns
- [ ] Min/max statistics per chunk to skip data that cannot match
- [ ] Command-line interface (`tinycol import`, `tinycol query`)
- [ ] Unit tests and CI