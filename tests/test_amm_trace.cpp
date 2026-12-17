// SPDX-FileCopyrightText: Copyright 2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// PROJECT AMM-1: opt-in memory trace core (vk_amm_trace.h). Must run with ORDER1886_AMM_TRACE unset.

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "video_core/renderer_vulkan/vk_amm_trace.h"

namespace fs = std::filesystem;
using namespace Vulkan::AmmTrace;

static std::vector<std::string> ReadLines(const fs::path& p) {
    std::ifstream in(p);
    std::vector<std::string> lines;
    for (std::string l; std::getline(in, l);) {
        lines.push_back(l);
    }
    return lines;
}

static size_t Columns(const std::string& line) {
    size_t n = 1;
    for (char c : line) {
        n += c == ',';
    }
    return n;
}

static std::string Field(const std::string& header, const std::string& row, const std::string& name) {
    size_t col = 0, start = 0;
    for (size_t pos; (pos = header.find(',', start)) != std::string::npos || start <= header.size();) {
        const std::string h = header.substr(start, pos == std::string::npos ? std::string::npos : pos - start);
        if (h == name) {
            break;
        }
        ++col;
        if (pos == std::string::npos) {
            return "<missing>";
        }
        start = pos + 1;
    }
    size_t s = 0;
    for (size_t i = 0; i < col; ++i) {
        s = row.find(',', s) + 1;
    }
    const size_t e = row.find(',', s);
    return row.substr(s, e == std::string::npos ? std::string::npos : e - s);
}

int main() {
    // 1. Enablement parsing and the default-off contract (this process has the variable unset).
    assert(!ParseEnabled(nullptr));
    assert(!ParseEnabled(""));
    assert(!ParseEnabled("0"));
    assert(ParseEnabled("trace.csv"));
    assert(std::getenv("ORDER1886_AMM_TRACE") == nullptr && "run the test with the trace unset");
    assert(!Enabled());
    Add(Get().img_bytes, 4096);
    Add(Get().stg_bytes[1], 16u << 20);
    Sub(Get().buf_bytes, 1);
    assert(Get().img_bytes.load() == 0 && Get().stg_bytes[1].load() == 0 && Get().buf_bytes.load() == 0);

    // 2. Rate gate: monotonic ns, fires immediately, then once per period, counts skipped periods.
    RateGate gate{1'000'000'000};
    assert(gate.Due(0));
    assert(!gate.Due(500'000'000));
    assert(gate.Due(1'000'000'000) && gate.missed == 0);
    assert(gate.Due(5'000'000'000) && gate.missed == 3);
    assert(!gate.Due(5'500'000'000));
    assert(gate.Due(6'000'000'000));

    // 3. Row formatting: header and row agree; unavailable metrics are NA, never 0.
    Row row;
    row.U("heap0_usage", 123);
    row.F("ratio", 0.5);
    row.NA("commit_bytes");
    const std::string header = FormatHeader(row);
    const std::string line = FormatRow(row);
    assert(header == "heap0_usage,ratio,commit_bytes");
    assert(line == "123,0.500,NA");
    assert(Columns(header) == Columns(line));

    const fs::path dir = fs::temp_directory_path() /
                         ("amm-trace-test-" + std::to_string(std::chrono::steady_clock::now()
                                                                 .time_since_epoch()
                                                                 .count()));
    fs::create_directories(dir);

    // 4. Sampler: header + rows at the configured period, strictly increasing monotonic time.
    std::atomic<int> reads{0};
    std::atomic<int> deeps{0};
    std::string deep_label;
    const fs::path csv = dir / "trace.csv";
    const fs::path mark = dir / "mark.txt";
    {
        std::ofstream(mark) << "S0 title idle!\n"; // marker already present at start (Review Focus 4)
        Sampler sampler(
            csv.string(), 200'000'000,
            [&](Row& r) {
                ++reads;
                r.U("value", 7);
                r.NA("missing");
            },
            [&](const std::string& label, unsigned index) {
                deep_label = label;
                assert(index == 0);
                ++deeps;
                return true;
            },
            mark.string());
        assert(sampler.Start());
        std::this_thread::sleep_for(std::chrono::milliseconds(1100));
        sampler.Stop();
        assert(sampler.write_errors.load() == 0);
    }
    assert(!fs::exists(mark) && "marker is consumed");
    assert(deeps.load() == 1 && deep_label == "S0_title_idle");
    const auto lines = ReadLines(csv);
    assert(lines.size() >= 5);
    const std::string& h = lines[0];
    assert(h.rfind("t_ns,unix_ms,tag,read_ns,prev_write_ns,deep_ns,missed,dropped,write_errors,", 0) == 0);
    assert(Field(h, lines[1], "tag") == "mark:S0_title_idle");
    assert(Field(h, lines[1], "deep_ns") != "NA");
    assert(Field(h, lines[2], "tag") == "sample" && Field(h, lines[2], "deep_ns") == "NA");
    assert(Field(h, lines[2], "missing") == "NA" && Field(h, lines[2], "value") == "7");
    unsigned long long prev = 0;
    for (size_t i = 1; i < lines.size(); ++i) {
        assert(Columns(lines[i]) == Columns(h));
        const unsigned long long t = std::stoull(Field(h, lines[i], "t_ns"));
        assert(i == 1 || t > prev);
        prev = t;
    }
    assert(reads.load() == int(lines.size() - 1));

    // 5. Never overwrite evidence: an existing file or a missing directory refuses to start.
    {
        Sampler again(csv.string(), 1'000'000'000, [](Row&) {}, nullptr, "");
        assert(!again.Start());
        Sampler nodir((dir / "no" / "such" / "dir.csv").string(), 1'000'000'000, [](Row&) {},
                      nullptr, "");
        assert(!nodir.Start());
    }

    // 6. Write failures are counted, not hidden (stream opened read-only).
    {
        const fs::path ro = dir / "readonly.csv";
        std::ofstream(ro) << "";
        std::FILE* file = std::fopen(ro.string().c_str(), "rb");
        assert(file);
        Sampler failing("", 100'000'000, [](Row& r) { r.U("v", 1); }, nullptr, "");
        assert(failing.StartWithFile(file));
        std::this_thread::sleep_for(std::chrono::milliseconds(350));
        failing.Stop();
        assert(failing.write_errors.load() > 0);
    }

    // 7. Rows reach the file while running (the runtime exits with _Exit, so Stop() may never flush);
    //    a failed deep snapshot counts as a write error; a throwing reader drops one sample, not the process;
    //    a second mark gets the next deep index.
    {
        const fs::path live = dir / "live.csv";
        const fs::path mark2 = dir / "mark2.txt";
        std::atomic<int> calls{0};
        std::vector<unsigned> indices;
        std::mutex indices_mutex;
        Sampler s(
            live.string(), 100'000'000,
            [&](Row& r) {
                if (++calls == 3) {
                    throw std::runtime_error("reader failure");
                }
                r.U("v", 1);
            },
            [&](const std::string&, unsigned index) {
                std::scoped_lock lock{indices_mutex};
                indices.push_back(index);
                return false; // snapshot failed
            },
            mark2.string());
        assert(s.Start());
        std::this_thread::sleep_for(std::chrono::milliseconds(450));
        const auto mid = ReadLines(live);
        assert(mid.size() >= 3 && "rows are flushed as they are written");
        std::ofstream(mark2) << "a\n";
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        std::ofstream(mark2) << "b\n";
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        s.Stop();
        assert(s.dropped.load() == 1);
        assert(s.write_errors.load() >= 2);
        std::scoped_lock lock{indices_mutex};
        assert(indices.size() == 2 && indices[0] == 0 && indices[1] == 1);
        const auto lines = ReadLines(live);
        assert(lines[0].find(",dropped,") != std::string::npos);
    }

    fs::remove_all(dir);
    std::printf("amm-trace-test: OK\n");
    return 0;
}
