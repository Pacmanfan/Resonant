// The test programs' runner contract (tests/support/test_runner_contract.h,
// REQ-DEVOPS-046, ADR-000278): scripts/run_tests.py lists the cases, gives each
// parallel process its own part of them and reads one result line per case.
// These cases start a second copy of this program and check what it does with
// the contract's variables. The probe cases at the end do nothing unless such a
// copy asks them to.
#include "../support/test_runner_contract.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

namespace {

namespace fs = std::filesystem;

struct Outcome {
    int exitCode = -1;
    std::string output;
};

// Runs this program again with only the contract variables given here: the
// ones this run received from the orchestrator are removed.
Outcome runSelf(const std::map<std::string, std::string>& variables, const std::string& arguments = "")
{
    std::string command = "env";
    for (const char* name : {"PROJECT_TEST_LIST", "PROJECT_TEST_CASES", "PROJECT_TEST_SHARD", "PROJECT_TEST_RESULTS",
                             "PROJECT_TEST_JUNIT", "PROJECT_TEST_CASE_TIMEOUT", "GTEST_FILTER", "GTEST_TOTAL_SHARDS",
                             "GTEST_SHARD_INDEX", "GTEST_OUTPUT", "RESONANT_RUNNER_PROBE", "RESONANT_RUNNER_CONTRACT_COPY"})
        command += std::string(" -u ") + name;
    // A copy never starts copies of its own, even when the contract it tests is
    // broken and it runs every case instead of listing them.
    command += " RESONANT_RUNNER_CONTRACT_COPY=1";
    for (const auto& [name, value] : variables)
        command += " " + name + "='" + value + "'";
    command += " '" + fs::read_symlink("/proc/self/exe").string() + "' " + arguments + " 2>&1";
    Outcome outcome;
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe)
        return outcome;
    char buffer[4096];
    while (const size_t n = std::fread(buffer, 1, sizeof buffer, pipe))
        outcome.output.append(buffer, n);
    const int status = pclose(pipe);
    outcome.exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    return outcome;
}

std::vector<std::string> listedCases(const std::string& output)
{
    std::vector<std::string> cases;
    std::istringstream in(output);
    for (std::string line; std::getline(in, line);)
        if (line.rfind("CASE ", 0) == 0)
            cases.push_back(line.substr(5));
    return cases;
}

// What GoogleTest itself would run with no flags: every case that is not
// disabled, in the order of registration.
std::vector<std::string> registeredCases()
{
    std::vector<std::string> cases;
    const ::testing::UnitTest& unit = *::testing::UnitTest::GetInstance();
    for (int s = 0; s < unit.total_test_suite_count(); ++s) {
        const ::testing::TestSuite& suite = *unit.GetTestSuite(s);
        for (int t = 0; t < suite.total_test_count(); ++t) {
            const ::testing::TestInfo& info = *suite.GetTestInfo(t);
            if (!resonant_tests::isDisabled(suite.name(), info.name()))
                cases.push_back(std::string(suite.name()) + "/" + info.name());
        }
    }
    return cases;
}

// Set in the copies this file starts (see runSelf).
bool insideACopy()
{
    return std::getenv("RESONANT_RUNNER_CONTRACT_COPY") != nullptr;
}

#define SKIP_INSIDE_A_COPY() \
    if (insideACopy())       \
    GTEST_SKIP() << "a copy started by another case: it starts no copies of its own"

class Scratch {
public:
    Scratch()
        : dir_(fs::temp_directory_path() / ("resonant-runner-contract-" + std::to_string(::getpid())))
    {
        fs::create_directories(dir_);
    }
    ~Scratch()
    {
        std::error_code ignored;
        fs::remove_all(dir_, ignored);
    }
    std::string file(const std::string& name, const std::vector<std::string>& lines = {}) const
    {
        const fs::path path = dir_ / name;
        std::ofstream out(path);
        for (const std::string& line : lines)
            out << line << "\n";
        return path.string();
    }

private:
    fs::path dir_;
};

struct Row {
    std::string name, status;
};

// The case rows of a results file (the summary line is not a case).
std::vector<Row> resultRows(const std::string& path, bool* summary = nullptr)
{
    std::vector<Row> rows;
    std::ifstream in(path);
    auto field = [](const std::string& line, const std::string& key) {
        const std::string marker = "\"" + key + "\": \"";
        const size_t at = line.find(marker);
        if (at == std::string::npos)
            return std::string();
        const size_t begin = at + marker.size();
        return line.substr(begin, line.find('"', begin) - begin);
    };
    for (std::string line; std::getline(in, line);) {
        if (line.find("\"summary\": true") != std::string::npos) {
            if (summary)
                *summary = true;
            continue;
        }
        rows.push_back({field(line, "group") + "/" + field(line, "name"), field(line, "status")});
    }
    return rows;
}

const std::vector<std::string> kProbes = {"RunnerContractProbe/Passes", "RunnerContractProbe/SkipsOnRequest",
                                          "RunnerContractProbe/FailsOnRequest",
                                          "RunnerContractProbe/HangsOnRequest"};

}  // namespace

TEST(RunnerContract, TheListingNamesEveryCaseOnceInTheOrderOfRegistration)
{
    SKIP_INSIDE_A_COPY();
    const Outcome listed = runSelf({{"PROJECT_TEST_LIST", "1"}});
    ASSERT_EQ(listed.exitCode, 0) << listed.output;
    const std::vector<std::string> cases = listedCases(listed.output);
    EXPECT_EQ(cases, registeredCases());
    EXPECT_EQ(std::set<std::string>(cases.begin(), cases.end()).size(), cases.size());
    EXPECT_NE(std::find(cases.begin(), cases.end(), "RunnerContract/TheListingNamesEveryCaseOnceInTheOrderOfRegistration"),
              cases.end());
    // The listing runs nothing: no result lines, no test output.
    EXPECT_EQ(listed.output.find("[ RUN"), std::string::npos);
}

TEST(RunnerContract, ShardsPartitionTheCasesWithoutLosingOrRepeatingOne)
{
    SKIP_INSIDE_A_COPY();
    const std::vector<std::string> all = registeredCases();
    std::vector<std::string> together;
    for (int shard = 0; shard < 3; ++shard) {
        const Outcome part = runSelf({{"PROJECT_TEST_LIST", "1"}, {"PROJECT_TEST_SHARD", std::to_string(shard) + "/3"}});
        ASSERT_EQ(part.exitCode, 0) << part.output;
        const std::vector<std::string> cases = listedCases(part.output);
        EXPECT_GE(cases.size(), all.size() / 3);
        together.insert(together.end(), cases.begin(), cases.end());
    }
    EXPECT_EQ(std::multiset<std::string>(together.begin(), together.end()),
              std::multiset<std::string>(all.begin(), all.end()));
    EXPECT_EQ(runSelf({{"PROJECT_TEST_SHARD", "3/3"}}).exitCode, 2);
}

TEST(RunnerContract, ACaseListRunsExactlyItsCasesAndRecordsEachWithItsStatus)
{
    SKIP_INSIDE_A_COPY();
    const Scratch scratch;
    const std::string cases = scratch.file("cases.txt", {"RunnerContractProbe/Passes", "RunnerContractProbe/SkipsOnRequest"});
    const std::string results = scratch.file("results.jsonl");
    const Outcome run = runSelf({{"PROJECT_TEST_CASES", cases}, {"PROJECT_TEST_RESULTS", results},
                                 {"RESONANT_RUNNER_PROBE", "skip"}});
    ASSERT_EQ(run.exitCode, 0) << run.output;
    bool summary = false;
    const std::vector<Row> rows = resultRows(results, &summary);
    ASSERT_EQ(rows.size(), 2u) << run.output;
    EXPECT_EQ(rows[0].name, "RunnerContractProbe/Passes");
    EXPECT_EQ(rows[0].status, "PASS");
    EXPECT_EQ(rows[1].name, "RunnerContractProbe/SkipsOnRequest");
    EXPECT_EQ(rows[1].status, "SKIP");
    EXPECT_TRUE(summary);
    // A name the program does not have selects nothing.
    const Outcome none = runSelf({{"PROJECT_TEST_CASES", scratch.file("none.txt", {"NoSuchSuite/NoSuchCase"})}});
    EXPECT_EQ(none.exitCode, 2) << none.output;
}

TEST(RunnerContract, AFailingCaseIsRecordedAndFailsTheProgram)
{
    SKIP_INSIDE_A_COPY();
    const Scratch scratch;
    const std::string results = scratch.file("results.jsonl");
    const Outcome run = runSelf({{"PROJECT_TEST_CASES", scratch.file("cases.txt", {"RunnerContractProbe/FailsOnRequest"})},
                                 {"PROJECT_TEST_RESULTS", results}, {"RESONANT_RUNNER_PROBE", "fail"}});
    EXPECT_EQ(run.exitCode, 1) << run.output;
    const std::vector<Row> rows = resultRows(results);
    ASSERT_EQ(rows.size(), 1u) << run.output;
    EXPECT_EQ(rows[0].status, "FAIL");
}

TEST(RunnerContract, TheWatchdogNamesTheCaseThatHangsAndEndsTheProgram)
{
    SKIP_INSIDE_A_COPY();
    const Scratch scratch;
    const std::string results = scratch.file("results.jsonl");
    const auto started = std::chrono::steady_clock::now();
    const Outcome run = runSelf({{"PROJECT_TEST_CASES", scratch.file("cases.txt", {"RunnerContractProbe/Passes",
                                                                                   "RunnerContractProbe/HangsOnRequest"})},
                                 {"PROJECT_TEST_RESULTS", results}, {"PROJECT_TEST_CASE_TIMEOUT", "1"},
                                 {"RESONANT_RUNNER_PROBE", "hang"}});
    EXPECT_EQ(run.exitCode, 124) << run.output;
    EXPECT_LT(std::chrono::steady_clock::now() - started, std::chrono::seconds(25));
    const std::vector<Row> rows = resultRows(results);
    ASSERT_EQ(rows.size(), 2u) << run.output;
    EXPECT_EQ(rows[0].status, "PASS");
    EXPECT_EQ(rows[1].name, "RunnerContractProbe/HangsOnRequest");
    EXPECT_EQ(rows[1].status, "TIMEOUT");
}

TEST(RunnerContract, TheFilterOptionSelectsByCaseNameAndRepeats)
{
    SKIP_INSIDE_A_COPY();
    const Outcome probes = runSelf({{"PROJECT_TEST_LIST", "1"}}, "--filter 'RunnerContractProbe/*'");
    ASSERT_EQ(probes.exitCode, 0) << probes.output;
    EXPECT_EQ(listedCases(probes.output), kProbes);
    const Outcome two = runSelf({{"PROJECT_TEST_LIST", "1"}},
                                "--filter RunnerContractProbe/Passes --filter=RunnerContractProbe/FailsOnRequest");
    EXPECT_EQ(listedCases(two.output),
              (std::vector<std::string>{"RunnerContractProbe/Passes", "RunnerContractProbe/FailsOnRequest"}));
    // GoogleTest's own filter still applies: the selections narrow each other.
    const Outcome both = runSelf({{"PROJECT_TEST_LIST", "1"}},
                                 "--gtest_filter='RunnerContractProbe.*-*Hangs*' --filter '*OnRequest'");
    EXPECT_EQ(listedCases(both.output),
              (std::vector<std::string>{"RunnerContractProbe/SkipsOnRequest", "RunnerContractProbe/FailsOnRequest"}));
}

TEST(RunnerContract, GoogleTestFilterSemanticsAreReproduced)
{
    using resonant_tests::gtestFilterSelects;
    using resonant_tests::wildcardMatch;
    EXPECT_TRUE(wildcardMatch("A*.B?", "Alpha.Bx"));
    EXPECT_FALSE(wildcardMatch("A*.B?", "Alpha.Bxy"));
    EXPECT_TRUE(wildcardMatch("*", ""));
    EXPECT_TRUE(gtestFilterSelects("*", "Suite.Name"));
    EXPECT_TRUE(gtestFilterSelects("Suite.*:Other.*", "Other.X"));
    EXPECT_FALSE(gtestFilterSelects("Suite.*-*Name", "Suite.Name"));
    EXPECT_TRUE(gtestFilterSelects("-Other.*", "Suite.Name"));
    EXPECT_TRUE(resonant_tests::isDisabled("DISABLED_Suite", "Name"));
    EXPECT_TRUE(resonant_tests::isDisabled("Suite", "DISABLED_Name"));
    EXPECT_FALSE(resonant_tests::isDisabled("Suite", "NameDISABLED_"));
}

// The probes: they pass unless a copy of the program started by the cases above
// asks for something else through RESONANT_RUNNER_PROBE.
namespace {
bool probeAsked(const char* what)
{
    const char* probe = std::getenv("RESONANT_RUNNER_PROBE");
    return probe && std::string(probe) == what;
}
}  // namespace

TEST(RunnerContractProbe, Passes) {}

TEST(RunnerContractProbe, SkipsOnRequest)
{
    if (probeAsked("skip"))
        GTEST_SKIP() << "asked to skip";
}

TEST(RunnerContractProbe, FailsOnRequest)
{
    if (probeAsked("fail"))
        FAIL() << "asked to fail";
}

TEST(RunnerContractProbe, HangsOnRequest)
{
    if (probeAsked("hang"))
        std::this_thread::sleep_for(std::chrono::seconds(30));
}
