// Test runner of the core tests. It implements the runner contract of
// scripts/run_tests.py (tests/support/test_runner_contract.h): a listing of
// the cases, a case list or a shard to run, a result line per case and a
// watchdog per case, and the JUnit report when PROJECT_TEST_JUNIT names a file.
#include "../support/test_runner_contract.h"

#include <gtest/gtest.h>

int main(int argc, char** argv)
{
    resonant_tests::junitBeforeInit();
    ::testing::InitGoogleTest(&argc, argv);
    if (const int exitCode = resonant_tests::applyRunnerContract(argc, argv); exitCode >= 0)
        return exitCode;
    return RUN_ALL_TESTS();
}
