// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#include "TestHarness.h"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>

int main(int argc, char** argv)
{
    std::string filter;
    if (argc >= 2)
    {
        filter = argv[1];
    }

    int passed = 0;
    int failed = 0;
    const auto startAll = std::chrono::steady_clock::now();

    for (const auto& tc : SpacewarTest::Registry())
    {
        if (!filter.empty() && tc.suite != filter && (tc.suite + "." + tc.name) != filter)
        {
            continue;
        }
        const auto t0 = std::chrono::steady_clock::now();
        try
        {
            tc.fn();
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::cout << "[PASS] " << tc.suite << "." << tc.name
                      << " (" << std::fixed << std::setprecision(3) << ms << " ms)\n";
            ++passed;
        }
        catch (const std::exception& ex)
        {
            std::cerr << "[FAIL] " << tc.suite << "." << tc.name << " -> " << ex.what() << "\n";
            ++failed;
        }
    }

    const double totalMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - startAll).count();
    std::cout << "\nSummary: " << passed << " passed, " << failed << " failed"
              << " (" << std::fixed << std::setprecision(3) << totalMs << " ms total)\n";
    return (failed == 0 && passed > 0) ? 0 : 1;
}
