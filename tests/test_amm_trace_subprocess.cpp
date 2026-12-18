// SPDX-FileCopyrightText: Copyright 2026 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// PROJECT AMM-1 (AMM-CP-003B-W2): subprocess integration test for opt-in trace ACTIVATION.
// The unit test (test_amm_trace.cpp) exercises only the disabled state and StartWithFile; the live
// C2-R1-BINS-on failure (no banner, no file despite ORDER1886_AMM_TRACE delivered to the process)
// requires testing the enabled path in a FRESH PROCESS with the environment configured before startup,
// including the runtime's own environment edits (ps4gpu.cpp `_putenv_s ORDER1886_GPU_USER_DIR`,
// vk_platform.cpp `setenv VK_DRIVER_FILES`) which happen before the renderer initialises.
// Parent/child: this exe re-invoked with `--amm-child <case> <workdir>`; results via files, no pipes.

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "video_core/renderer_vulkan/vk_amm_trace.h"

#ifdef _WIN32
#include <process.h>
#include <windows.h>
#else
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace fs = std::filesystem;
using namespace Vulkan::AmmTrace;

namespace {

int g_failures = 0;
int g_checks = 0;

// Mechanism evidence (AMM-CP-003B-W2): a namespace-scope dynamic initializer runs during static
// initialisation; record what getenv sees AT THAT MOMENT (before main) vs. later in the child body.
const char* const kStaticInitEnv = std::getenv("ORDER1886_AMM_TRACE");

void Check(bool ok, const std::string& what) {
    ++g_checks;
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok) {
        ++g_failures;
    }
}

void SetVar(const char* key, const char* value) {
#ifdef _WIN32
    _putenv_s(key, value ? value : ""); // empty value removes (MSVCRT semantics)
#else
    if (value) {
        setenv(key, value, 1);
    } else {
        unsetenv(key);
    }
#endif
}

std::string ReadFile(const fs::path& p) {
    std::ifstream in(p);
    std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return all;
}

std::string ResultValue(const std::string& blob, const std::string& key) {
    const size_t pos = blob.find(key + "=");
    if (pos == std::string::npos) {
        return "<missing>";
    }
    const size_t end = blob.find('\n', pos);
    return blob.substr(pos + key.size() + 1, end == std::string::npos ? std::string::npos : end - pos - key.size() - 1);
}

// --------------------------------------------------------------------------- child

int RunChild(const std::string& name, const fs::path& wd) {
    const fs::path result = wd / "result.txt";
    std::ofstream out(result);
    freopen((wd / "child-stderr.txt").string().c_str(), "w", stderr);

    // Raw CRT view of the variable before anything touches AmmTrace symbols.
    const char* entry_raw = std::getenv("ORDER1886_AMM_TRACE");
    out << "ENV_AT_ENTRY=" << (entry_raw ? entry_raw : "<null>") << '\n';

    if (name == "edits") {
        // Mirror the runtime's own environment edit, in live order, BEFORE first use of the
        // activation state: ps4gpu.cpp:232 runs `_putenv_s("ORDER1886_GPU_USER_DIR", …)` during gpu
        // shim init, which precedes Vulkan Instance creation (where StartSampler reads the flag).
        // (vk_platform.cpp's setenv("VK_DRIVER_FILES",…) is macOS-only; not part of the Windows chain.)
        const std::string gpu_user = (wd / "gpuuser").string();
#ifdef _WIN32
        _putenv_s("ORDER1886_GPU_USER_DIR", gpu_user.c_str());
#else
        setenv("ORDER1886_GPU_USER_DIR", gpu_user.c_str(), 0);
#endif
    }

    const char* at_check = std::getenv("ORDER1886_AMM_TRACE");
    out << "ENV_AT_CHECK=" << (at_check ? at_check : "<null>") << '\n';
    out << "STATIC_INIT_ENV=" << (kStaticInitEnv ? kStaticInitEnv : "<null>") << '\n';
    out << "ENABLED=" << (Enabled() ? 1 : 0) << '\n';
    out << "KTRACE_PATH=[" << kTracePath << "]\n";

    if (name == "unset" || name == "empty" || name == "zero") {
        out << "DISABLED_OK=1\n";
        return 0;
    }

    // Enabled-path cases: exercise Sampler::Start() from the env-provided path (no VMA needed).
    const std::string path = at_check ? at_check : std::string();
    if (path.empty()) {
        out << "PATH_EMPTY=1\n";
        return 1;
    }
    std::atomic<int> reader_calls{0};
    std::atomic<int> deep_calls{0};
    Sampler sampler{path, 100'000'000ull, // 100 ms period keeps the test fast
                    [&](Row& row) {
                        reader_calls.fetch_add(1);
                        row.U("test_reader_calls", static_cast<u64>(reader_calls.load()));
                    },
                    [&](const std::string& label, unsigned index) {
                        deep_calls.fetch_add(1);
                        std::ofstream d(fs::path(path).string() + ".deep-" + std::to_string(index) + "-" + label + ".json");
                        d << "{\"label\":\"" << label << "\"}\n";
                        return true;
                    },
                    path + ".mark"};
    const bool started = sampler.Start();
    out << "START=" << (started ? 1 : 0) << '\n';
    if (!started) {
        return 0; // invalid/existing: failure reporting asserted by the parent via child-stderr.txt
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(350)); // >= 3 sample periods
    { // Review F5: publish the mark atomically — TakeMark polls exists() and must never observe
      // a created-but-unwritten file (would fall back to the "mark" label).
        std::ofstream m(path + ".mark.tmp");
        m << "integration mark\n";
    }
    fs::rename(path + ".mark.tmp", path + ".mark");
    std::this_thread::sleep_for(std::chrono::milliseconds(350));
    sampler.Stop();
    out << "READER_CALLS=" << reader_calls.load() << '\n';
    out << "DEEP_CALLS=" << deep_calls.load() << '\n';
    out << "ROWS=" << sampler.rows.load() << '\n';
    out << "DROPPED=" << sampler.dropped.load() << '\n';
    out << "WRITE_ERRORS=" << sampler.write_errors.load() << '\n';
    out << "EXISTS=" << (fs::exists(path) ? 1 : 0) << '\n';
    out << "MARK_CONSUMED=" << (fs::exists(path + ".mark") ? 0 : 1) << '\n';
    return 0;
}

// --------------------------------------------------------------------------- parent

std::string SelfPath() {
#ifdef _WIN32
    char buf[MAX_PATH * 2];
    const DWORD n = GetModuleFileNameA(nullptr, buf, sizeof(buf));
    return std::string(buf, n);
#else
    return fs::read_symlink("/proc/self/exe").string();
#endif
}

struct ChildRun {
    int exit_code = -1;
    std::string result;
    std::string stderr_text;
};

ChildRun RunCase(const std::string& name, const fs::path& wd, const char* env_value) {
    SetVar("ORDER1886_AMM_TRACE", env_value);
    fs::create_directories(wd);
    const std::string self = SelfPath();
    const std::string wd_str = wd.string();
#ifdef _WIN32
    // Review F4: _spawnv concatenates arguments WITHOUT quoting — quote them so the test also works
    // on hosts whose %TEMP% (or repo path) contains spaces.
    const std::string a1 = "\"--amm-child\"", a2 = '"' + name + '"', a3 = '"' + wd_str + '"';
#else
    const std::string a1 = "--amm-child", a2 = name, a3 = wd_str;
#endif
    std::vector<const char*> argv{self.c_str(), a1.c_str(), a2.c_str(), a3.c_str(), nullptr};
    ChildRun run;
#ifdef _WIN32
    run.exit_code = _spawnv(_P_WAIT, self.c_str(), argv.data());
#else
    pid_t pid = 0;
    if (posix_spawn(&pid, self.c_str(), nullptr, nullptr, const_cast<char* const*>(argv.data()), environ) != 0) {
        return run;
    }
    int status = 0;
    waitpid(pid, &status, 0);
    run.exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
    run.result = ReadFile(wd / "result.txt");
    run.stderr_text = ReadFile(wd / "child-stderr.txt");
    SetVar("ORDER1886_AMM_TRACE", nullptr);
    return run;
}

long Pid() {
#ifdef _WIN32
    return static_cast<long>(GetCurrentProcessId());
#else
    return static_cast<long>(::getpid());
#endif
}

fs::path TempRoot() {
    fs::path base = fs::temp_directory_path() / ("amm-trace-sub-" + std::to_string(Pid()));
    fs::remove_all(base);
    fs::create_directories(base);
    return base;
}

} // namespace

int main(int argc, char** argv) {
    if (argc >= 4 && std::strcmp(argv[1], "--amm-child") == 0) {
        return RunChild(argv[2], argv[3]);
    }
    const fs::path root = TempRoot();

    // 1-3: default-off contract — unset, empty, "0" must all stay disabled.
    {
        const auto r = RunCase("unset", root / "c-unset", nullptr);
        Check(r.exit_code == 0 && ResultValue(r.result, "ENABLED") == "0", "unset: disabled");
        Check(ResultValue(r.result, "DISABLED_OK") == "1", "unset: child completed");
    }
    {
        const auto r = RunCase("empty", root / "c-empty", "");
        Check(r.exit_code == 0 && ResultValue(r.result, "ENABLED") == "0", "empty value: disabled");
    }
    {
        const auto r = RunCase("zero", root / "c-zero", "0");
        Check(r.exit_code == 0 && ResultValue(r.result, "ENABLED") == "0", "value 0: disabled");
    }

    // 4: valid path — activation, sampler start/stop, reader execution, rows, mark handling.
    {
        const fs::path wd = root / "c-valid";
        const auto trace = (wd / "amm-trace.csv").string();
        const auto r = RunCase("valid", wd, trace.c_str());
        std::printf("INFO valid: ENV_AT_ENTRY=%s STATIC_INIT_ENV=%s ENABLED=%s KTRACE_PATH=%s\n",
                    ResultValue(r.result, "ENV_AT_ENTRY").c_str(),
                    ResultValue(r.result, "STATIC_INIT_ENV").c_str(),
                    ResultValue(r.result, "ENABLED").c_str(),
                    ResultValue(r.result, "KTRACE_PATH").c_str());
        Check(r.exit_code == 0, "valid: child exit 0");
        Check(ResultValue(r.result, "ENABLED") == "1", "valid: enabled from pre-startup env");
        Check(ResultValue(r.result, "START") == "1", "valid: sampler started");
        Check(ResultValue(r.result, "EXISTS") == "1", "valid: trace file created");
        Check(std::stoi(ResultValue(r.result, "READER_CALLS")) >= 3, "valid: light reader executed per period");
        Check(std::stoi(ResultValue(r.result, "ROWS")) >= 3, "valid: rows written");
        Check(ResultValue(r.result, "DROPPED") == "0", "valid: no dropped samples");
        Check(ResultValue(r.result, "WRITE_ERRORS") == "0", "valid: no write errors");
        Check(ResultValue(r.result, "DEEP_CALLS") == "1", "valid: deep reader ran once for the mark");
        Check(ResultValue(r.result, "MARK_CONSUMED") == "1", "valid: mark file consumed");
        // The "AMM trace: writing" banner lives in StartSampler (needs a VMA allocator; verified by
        // the authorized live smoke run). Here assert the failure report is ABSENT for a good start.
        Check(r.stderr_text.find("AMM trace: cannot") == std::string::npos, "valid: no failure report on stderr");
        const std::string csv = ReadFile(wd / "amm-trace.csv");
        Check(csv.rfind("t_ns,unix_ms,tag,", 0) == 0, "valid: csv header");
        Check(csv.find(",mark:integration_mark,") != std::string::npos, "valid: mark row labelled and sanitised");
        Check(csv.find("test_reader_calls") != std::string::npos, "valid: reader fields present in csv");
    }

    // 5: trace path containing spaces (spaces live in the ENV VALUE — _spawnv does not quote argv,
    // so the workdir passed as an argument must stay space-free).
    {
        const fs::path wd = root / "c-spaces";
        fs::create_directories(root / "dir with spaces");
        const auto trace = (root / "dir with spaces" / "trace file.csv").string();
        const auto r = RunCase("spaces", wd, trace.c_str());
        Check(r.exit_code == 0 && ResultValue(r.result, "ENABLED") == "1", "spaces: enabled");
        Check(ResultValue(r.result, "START") == "1" && ResultValue(r.result, "EXISTS") == "1",
              "spaces: trace file created through spaced path");
    }

    // 6: invalid path (missing directory) — activation true, start fails LOUDLY, no file.
    {
        const fs::path wd = root / "c-invalid";
        const auto trace = (wd / "no-such-dir" / "amm-trace.csv").string();
        const auto r = RunCase("invalid", wd, trace.c_str());
        Check(r.exit_code == 0 && ResultValue(r.result, "ENABLED") == "1", "invalid: enabled (path parsed)");
        Check(ResultValue(r.result, "START") == "0", "invalid: start refused");
        Check(r.stderr_text.find("cannot create new trace file") != std::string::npos,
              "invalid: failure reported on stderr");
        Check(!fs::exists(trace), "invalid: no file created");
    }

    // 7: existing trace file — exclusive creation must refuse and preserve the original.
    {
        const fs::path wd = root / "c-existing";
        fs::create_directories(wd);
        const auto trace = wd / "amm-trace.csv";
        { std::ofstream o(trace); o << "ORIGINAL\n"; }
        const auto r = RunCase("existing", wd, trace.string().c_str());
        Check(r.exit_code == 0 && ResultValue(r.result, "ENABLED") == "1", "existing: enabled");
        Check(ResultValue(r.result, "START") == "0", "existing: start refused (wx exclusive)");
        Check(ReadFile(trace) == "ORIGINAL\n", "existing: original content preserved");
        Check(r.stderr_text.find("cannot create new trace file") != std::string::npos,
              "existing: failure reported on stderr");
    }

    // 8: LIVE REPRODUCTION — runtime's own environment edits before first activation-state use.
    {
        const fs::path wd = root / "c-edits";
        const auto trace = (wd / "amm-trace.csv").string();
        const auto r = RunCase("edits", wd, trace.c_str());
        Check(r.exit_code == 0, "edits: child exit 0");
        Check(ResultValue(r.result, "ENV_AT_ENTRY").find("amm-trace.csv") != std::string::npos,
              "edits: variable present in child env at entry");
        Check(ResultValue(r.result, "ENV_AT_CHECK").find("amm-trace.csv") != std::string::npos,
              "edits: variable still visible to getenv after runtime-style env edits");
        Check(ResultValue(r.result, "ENABLED") == "1",
              "edits: activation state TRUE despite pre-first-use env edits (live C2 sequence)");
        Check(ResultValue(r.result, "START") == "1" && ResultValue(r.result, "EXISTS") == "1",
              "edits: sampler started and file created after env edits");
    }

    fs::remove_all(root);
    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
