# Adaptive Cache Engine

**Bu-Ali Sina University — Data Structures (4051)**  
**Instructor:** Dr. Ali Javidani

40412358022 Sonia Sateh  
40412358052 Abolfazl Maleki  

Repository Link: [https://github.com/soniasaate/Cache-Engine.git](https://github.com/soniasaate/Cache-Engine.git)

---

## 📌 Overview

A C++17 cache simulation and benchmarking engine that implements fixed replacement policies (**FIFO**, **LRU**, and **LFU**), a window-based **Adaptive** policy controller, reproducible workload generators, fair side-by-side comparisons, CSV result export, and automated unit tests.

Caches operate under strict memory limits, so eviction decisions directly affect hit rate and backend load. This project models key-value cache behavior through an interactive CLI and replay harness, allowing you to inspect cache ordering, compare static policies against an adaptive controller on identical request streams, and export metrics for plotting.

---

## ✨ Key Capabilities & Architecture

- **Custom Data Structures:** Hand-implemented doubly linked lists with circular sentinel nodes (`Link` / `Node`) paired with `std::unordered_map` for key lookup. `FIFO` and `LRU` achieve O(1) average-case operations, while `LFU` uses `std::map` frequency buckets with LRU tie-breaking (O(log F)).
- **Adaptive Policy Controller:** Records recent `GET` keys in a fixed-size circular buffer (`windowBuffer_`). Once filled to `W`, it evaluates fresh `FIFO` and `LRU` shadow caches with matching capacity every `E` requests—without mutating primary cache statistics—and switches only when one policy holds a strict hit-count advantage.
- **Workload Generation & Fair Comparison:** Supports synthetic `HOT`, `SCAN`, `CHANGING`, and `RANDOM` workloads, saving/replaying workload files (`PUT`, `GET`, `REMOVE`), deterministic `SEED` control, and `COMPARE` runs across all modes.
- **CSV Export & Automated Tests:** Appends structured benchmark rows (`workload`, `mode`, `capacity`, `requests`, `hits`, `misses`, `hit_rate_percent`, `miss_rate_percent`, `evictions`, `switches`) and includes CTest unit tests covering eviction rules, LFU tie-breaking, adaptive switching, edge cases, I/O, and CSV escaping.

---

## 🛠️ Build & Run Instructions

### Prerequisites
- CMake 3.16+
- MinGW (`g++` with C++17 support)

### Build, Test & Run (Windows / MinGW)

1. Clone the repository:
   ```bash
   git clone https://github.com/soniasaate/Cache-Engine.git
   cd Cache-Engine
   ```

2. Configure and build:
   ```bash
   cmake -G "MinGW Makefiles" -S . -B build-mingw
   cmake --build build-mingw
   ```

3. Run automated tests:
   ```bash
   ctest --test-dir build-mingw --output-on-failure
   ```

4. Run the program:
   ```bash
   .\build-mingw\adaptive_cache.exe
   ```

---

## 📁 Project Layout

```text
├── include/
│   ├── cache.hpp
│   └── workload.hpp
├── src/
│   ├── cache.cpp
│   ├── main.cpp
│   └── workload.cpp
├── tests/
│   └── cache_tests.cpp
└── CMakeLists.txt
```

---

## 💻 CLI Commands

| Command | Description |
| :--- | :--- |
| `CREATE <capacity>` | Initialize a new cache with a positive capacity and reset stats |
| `PUT <key> <value>` | Insert a new entry or update an existing key's value |
| `GET <key>` | Look up a key, record a hit/miss, and update recency/frequency |
| `REMOVE <key>` | Delete a key and unlink it from all active structures |
| `DISPLAY` | Show current entries and policy-specific ordering |
| `STATS` | Print capacity, size, hits, misses, hit rate, evictions, switches, and `W/E` |
| `CLEAR` | Remove all entries and reset statistics |
| `MODE FIFO\|LRU\|LFU\|ADAPTIVE` | Switch the active cache mode |
| `WINDOW <W> <E>` | Configure the rolling window size (`W`) and evaluation interval (`E`) |
| `SEED <number>` | Set the `std::mt19937` seed for reproducible workloads |
| `GENERATE HOT\|SCAN\|CHANGING\|RANDOM <count> [hot-size]` | Generate a synthetic `GET` workload |
| `SAVEWORKLOAD <path>` | Save the last generated workload to disk |
| `REPLAY LAST \| FILE <path> \| <type> <count> [hot-size]` | Execute a workload against the active cache |
| `COMPARE LAST \| <type> <count> [hot-size]` | Benchmark `FIFO`, `LRU`, `LFU`, and `ADAPTIVE` on the same trace |
| `EXPORT <path.csv>` | Append the latest `COMPARE` results to a CSV file |
| `HELP` / `EXIT` | Print command usage or exit the CLI |

---

## 🚀 Example Session

```text
> CREATE 8
> WINDOW 100 25
> SEED 4051
> COMPARE CHANGING 2000 10
> EXPORT results.csv
> EXIT
```