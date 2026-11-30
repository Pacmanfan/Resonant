// The test programs' half of the runner contract of scripts/run_tests.py
// (REQ-DEVOPS-046, ADR-000186, ADR-000278), shared by the core and the
// application test programs. With it the orchestrator lists a program's cases,
// gives each of several parallel processes its own part of them, runs the
// timing-sensitive ones alone afterwards and reads a result per case.
//
// A case is named "<test suite>/<test>", as GoogleTest's JUnit report names it
// (classname/name): "PythonUiTest/ALongScriptIsInterruptedAndNeverBlocksTheInterface".
//
//   PROJECT_TEST_LIST=1          print "CASE <name>" for every case the run would
//                                execute, in execution order, and exit 0
//   PROJECT_TEST_CASES=<file>    run only the cases named in the file, one per line
//   PROJECT_TEST_SHARD=<i>/<n>   run every n-th of the selected cases, from the i-th
//   --filter <pattern>           (repeatable) run only the cases whose name matches
//                                a pattern ('*' and '?' wildcards; without them, the
//                                exact name)
//   PROJECT_TEST_RESULTS=<file>  append one JSON line per finished case,
//                                {"group": suite, "name": test, "status": PASS|FAIL|SKIP,
//                                "seconds": s}, flushed line by line so that a crash
//                                leaves the cases before it recorded
//   PROJECT_TEST_CASE_TIMEOUT=<s> while results are written: a case running longer
//                                (default 600 s, 0: no limit) is recorded TIMEOUT and
//                                the program exits 124
//   PROJECT_TEST_JUNIT=<file>    GoogleTest's XML report (set before InitGoogleTest,
//                                which configures the report: see junitBeforeInit)
//
// These selections narrow GoogleTest's own (--gtest_filter,
// --gtest_also_run_disabled_tests). Without any of them GoogleTest's selection
// is left as it is. A selection that leaves no case exits 2 (no case selected).
#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace resonant_tests {

// '*' matches any sequence, '?' one character (GoogleTest's filter wildcards).
inline bool wildcardMatch(const char* pattern, const char* text)
{
    const char* star = nullptr;
    const char* resume = nullptr;
    while (*text) {
        if (*pattern == '?' || (*pattern && *pattern != '*' && *pattern == *text)) {
            ++pattern;
            ++text;
        } else if (*pattern == '*') {
            star = pattern++;
            resume = text;
        } else if (star) {
            pattern = star + 1;
            text = ++resume;
        } else {
            return false;
        }
    }
    while (*pattern == '*')
        ++pattern;
    return *pattern == '\0';
}

// One of the ':'-separated patterns matches.
inline bool matchesAnyPattern(const std::string& patterns, const std::string& text)
{
    size_t begin = 0;
    while (begin <= patterns.size()) {
        const size_t end = std::min(patterns.find(':', begin), patterns.size());
        if (end > begin && wildcardMatch(patterns.substr(begin, end - begin).c_str(), text.c_str()))
            return true;
        begin = end + 1;
    }
    return false;
}

// GoogleTest's --gtest_filter: "POSITIVE[-NEGATIVE]" against "Suite.Name".
inline bool gtestFilterSelects(const std::string& filter, const std::string& fullName)
{
    const size_t dash = filter.find('-');
    const std::string positive = filter.substr(0, dash);
    const std::string negative = dash == std::string::npos ? std::string() : filter.substr(dash + 1);
    return matchesAnyPattern(positive.empty() ? std::string("*") : positive, fullName)
        && !matchesAnyPattern(negative, fullName);
}

inline bool isDisabled(const std::string& suite, const std::string& name)
{
    static const std::string disabled = "DISABLED_*:*/DISABLED_*";
    return matchesAnyPattern(disabled, suite) || matchesAnyPattern(disabled, name);
}

inline std::string jsonString(const std::string& text)
{
    std::string out = "\"";
    for (const unsigned char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += static_cast<char>(c);
        } else if (c < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof escaped, "\\u%04x", c);
            out += escaped;
        } else {
            out += static_cast<char>(c);
        }
    }
    return out + "\"";
}

// Writes the JSON lines of PROJECT_TEST_RESULTS and watches the running case.
class JsonResults : public ::testing::EmptyTestEventListener {
public:
    JsonResults(std::string path, double caseTimeoutSeconds)
        : state_(std::make_shared<State>())
    {
        state_->path = std::move(path);
        if (caseTimeoutSeconds > 0) {
            // Detached: it holds the state it needs, so it may outlive this
            // listener at the very end of the program.
            std::thread(watch, state_, caseTimeoutSeconds).detach();
        }
    }
    ~JsonResults() override { stop(); }

    void OnTestStart(const ::testing::TestInfo& info) override
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->running = true;
        state_->suite = info.test_suite_name();
        state_->name = info.name();
        state_->started = std::chrono::steady_clock::now();
    }

    void OnTestEnd(const ::testing::TestInfo& info) override
    {
        const ::testing::TestResult& result = *info.result();
        const char* status = result.Skipped() ? "SKIP" : result.Failed() ? "FAIL" : "PASS";
        int failures = 0;
        for (int i = 0; i < result.total_part_count(); ++i)
            failures += result.GetTestPartResult(i).failed() ? 1 : 0;
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->running = false;
        state_->write(row(info.test_suite_name(), info.name(), status,
                          static_cast<double>(result.elapsed_time()) / 1000.0, failures));
    }

    // A failure outside any case (a suite's set-up or tear-down) is named too.
    void OnTestSuiteEnd(const ::testing::TestSuite& suite) override
    {
        if (!suite.ad_hoc_test_result().Failed())
            return;
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->write(row(suite.name(), "(set-up or tear-down of the suite)", "FAIL", 0.0, 1));
    }

    void OnTestProgramEnd(const ::testing::UnitTest& unit) override
    {
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            if (unit.ad_hoc_test_result().Failed())
                state_->write(row("", "(global set-up or tear-down)", "FAIL", 0.0, 1));
            state_->write("{\"summary\": true, \"selected\": " + std::to_string(unit.test_to_run_count())
                          + ", \"passed\": " + std::to_string(unit.successful_test_count())
                          + ", \"failed\": " + std::to_string(unit.failed_test_count())
                          + ", \"skipped\": " + std::to_string(unit.skipped_test_count()) + "}");
        }
        stop();
    }

private:
    struct State {
        std::mutex mutex;
        std::condition_variable wake;
        std::string path;
        std::FILE* file = nullptr;
        bool running = false;
        bool stopped = false;
        std::string suite, name;
        std::chrono::steady_clock::time_point started;

        // Opened on the first line, appended to: another copy of the program
        // started by a test inherits the variable and must not truncate it.
        void write(const std::string& line)
        {
            if (!file)
                file = std::fopen(path.c_str(), "a");
            if (!file)
                return;
            std::fputs((line + "\n").c_str(), file);
            std::fflush(file);
        }
    };

    static std::string row(const std::string& suite, const std::string& name, const char* status,
                           double seconds, int failures)
    {
        char time[32];
        std::snprintf(time, sizeof time, "%.3f", seconds);
        return "{\"group\": " + jsonString(suite) + ", \"name\": " + jsonString(name) + ", \"status\": \""
            + status + "\", \"seconds\": " + time + ", \"failures\": " + std::to_string(failures) + "}";
    }

    static void watch(std::shared_ptr<State> state, double limitSeconds)
    {
        const auto limit = std::chrono::duration<double>(limitSeconds);
        std::unique_lock<std::mutex> lock(state->mutex);
        while (!state->stopped) {
            if (state->running && std::chrono::steady_clock::now() - state->started > limit) {
                state->write(row(state->suite, state->name, "TIMEOUT", limitSeconds, 1));
                std::fprintf(stderr, "\nWATCHDOG: %s/%s ran longer than %.0f s; stopping the program\n",
                             state->suite.c_str(), state->name.c_str(), limitSeconds);
                std::fflush(stderr);
                std::_Exit(124);
            }
            state->wake.wait_for(lock, std::chrono::seconds(1));
        }
    }

    void stop()
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        state_->stopped = true;
        state_->wake.notify_all();
    }

    std::shared_ptr<State> state_;
};

// PROJECT_TEST_JUNIT: called before ::testing::InitGoogleTest, which sets up
// the XML report from the output flag.
inline void junitBeforeInit()
{
    if (const char* report = std::getenv("PROJECT_TEST_JUNIT"); report && *report)
        GTEST_FLAG_SET(output, std::string("xml:") + report);
}

// Applies the contract after ::testing::InitGoogleTest(&argc, argv), which has
// taken GoogleTest's own flags out of argv; takes the --filter options out
// too. Returns -1 to go on, or the exit code of a run that ends here: 0 after
// a listing, 2 when nothing is selected.
inline int applyRunnerContract(int& argc, char** argv)
{
    std::vector<std::string> filters;
    int kept = 1;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--filter" && i + 1 < argc)
            filters.emplace_back(argv[++i]);
        else if (arg.rfind("--filter=", 0) == 0)
            filters.push_back(arg.substr(9));
        else
            argv[kept++] = argv[i];
    }
    argc = kept;
    argv[argc] = nullptr;

    const char* list = std::getenv("PROJECT_TEST_LIST");
    const bool listing = list && std::strcmp(list, "1") == 0;
    const char* casesFile = std::getenv("PROJECT_TEST_CASES");
    const char* shard = std::getenv("PROJECT_TEST_SHARD");
    const bool haveCases = casesFile && *casesFile;
    const bool haveShard = shard && *shard;

    if (listing || haveCases || haveShard || !filters.empty()) {
        std::set<std::string> wanted;
        if (haveCases) {
            std::ifstream in(casesFile);
            if (!in) {
                std::fprintf(stderr, "PROJECT_TEST_CASES: cannot read %s\n", casesFile);
                return 2;
            }
            for (std::string line; std::getline(in, line);) {
                while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
                    line.pop_back();
                if (!line.empty())
                    wanted.insert(line);
            }
        }
        int shardIndex = 0, shardCount = 1;
        if (haveShard && (std::sscanf(shard, "%d/%d", &shardIndex, &shardCount) != 2 || shardCount < 1
                          || shardIndex < 0 || shardIndex >= shardCount)) {
            std::fprintf(stderr, "PROJECT_TEST_SHARD: expected <index>/<count>, got '%s'\n", shard);
            return 2;
        }

        // GoogleTest's own selection first, in the order it runs the cases.
        const std::string gtestFilter = GTEST_FLAG_GET(filter);
        const bool alsoDisabled = GTEST_FLAG_GET(also_run_disabled_tests);
        std::vector<std::string> names, fullNames;
        size_t position = 0;
        const ::testing::UnitTest& unit = *::testing::UnitTest::GetInstance();
        for (int s = 0; s < unit.total_test_suite_count(); ++s) {
            const ::testing::TestSuite& suite = *unit.GetTestSuite(s);
            for (int t = 0; t < suite.total_test_count(); ++t) {
                const ::testing::TestInfo& info = *suite.GetTestInfo(t);
                const std::string full = std::string(suite.name()) + "." + info.name();
                const std::string name = std::string(suite.name()) + "/" + info.name();
                if (!gtestFilterSelects(gtestFilter, full) || (!alsoDisabled && isDisabled(suite.name(), info.name())))
                    continue;
                if (haveCases && !wanted.count(name))
                    continue;
                bool matched = filters.empty();
                for (const std::string& pattern : filters)
                    matched = matched || wildcardMatch(pattern.c_str(), name.c_str());
                if (!matched)
                    continue;
                if (static_cast<int>(position++ % static_cast<size_t>(shardCount)) != shardIndex)
                    continue;
                names.push_back(name);
                fullNames.push_back(full);
            }
        }
        if (haveCases && wanted.size() > names.size()) {
            std::set<std::string> found(names.begin(), names.end());
            for (const std::string& name : wanted)
                if (!found.count(name))
                    std::fprintf(stderr, "PROJECT_TEST_CASES: no case %s in this program\n", name.c_str());
        }
        if (listing) {
            for (const std::string& name : names)
                std::printf("CASE %s\n", name.c_str());
            std::fflush(stdout);
            return 0;
        }
        if (names.empty()) {
            std::fprintf(stderr, "no case selected\n");
            return 2;
        }
        // The exact names: GoogleTest then runs these and nothing else.
        std::string selected;
        for (const std::string& full : fullNames)
            selected += (selected.empty() ? "" : ":") + full;
        GTEST_FLAG_SET(filter, selected);
    }

    if (const char* results = std::getenv("PROJECT_TEST_RESULTS"); results && *results) {
        double timeout = 600.0;
        if (const char* value = std::getenv("PROJECT_TEST_CASE_TIMEOUT"); value && *value)
            timeout = std::atof(value);
        ::testing::UnitTest::GetInstance()->listeners().Append(new JsonResults(results, timeout));
    }
    return -1;
}

}  // namespace resonant_tests
