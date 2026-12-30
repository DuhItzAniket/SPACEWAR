// Copyright (c) 2026 Aniket Kumar / SPACEWAR Contributors. MIT License.

#pragma once

#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace SpacewarTest
{

struct TestCase
{
    std::string suite;
    std::string name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& Registry()
{
    static std::vector<TestCase> reg;
    return reg;
}

inline void RegisterTest(std::string suite, std::string name, std::function<void()> fn)
{
    Registry().push_back({std::move(suite), std::move(name), std::move(fn)});
}

struct AutoReg
{
    AutoReg(const char* suite, const char* name, std::function<void()> fn)
    {
        RegisterTest(suite, name, std::move(fn));
    }
};

inline void Fail(const char* file, int line, const std::string& msg)
{
    std::ostringstream oss;
    oss << file << ":" << line << ": " << msg;
    throw std::runtime_error(oss.str());
}

} // namespace SpacewarTest

#define SW_TEST(Suite, Name) \
    static void TestFn_##Suite##_##Name(); \
    static ::SpacewarTest::AutoReg TestReg_##Suite##_##Name(#Suite, #Name, TestFn_##Suite##_##Name); \
    static void TestFn_##Suite##_##Name()

#define SW_EXPECT_TRUE(cond) \
    do { if (!(cond)) { ::SpacewarTest::Fail(__FILE__, __LINE__, "Expected true: " #cond); } } while (0)

#define SW_EXPECT_FALSE(cond) \
    do { if ((cond)) { ::SpacewarTest::Fail(__FILE__, __LINE__, "Expected false: " #cond); } } while (0)

#define SW_EXPECT_EQ(a, b) \
    do { if (!((a) == (b))) { \
        std::ostringstream _sw_ss; \
        _sw_ss << "Expected equal: " #a " vs " #b; \
        ::SpacewarTest::Fail(__FILE__, __LINE__, _sw_ss.str()); \
    } } while (0)

#define SW_EXPECT_NEAR(a, b, eps) \
    do { \
        const double _va = static_cast<double>(a); \
        const double _vb = static_cast<double>(b); \
        if (std::fabs(_va - _vb) > static_cast<double>(eps)) { \
            std::ostringstream _sw_ss; \
            _sw_ss << "Expected near (" #eps "): " << _va << " vs " << _vb; \
            ::SpacewarTest::Fail(__FILE__, __LINE__, _sw_ss.str()); \
        } \
    } while (0)
