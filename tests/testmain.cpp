/*
 * testmain.cpp - Runs every registered TEST and reports the results.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "test.h"

#include <cstdio>

namespace {
    struct TestCase {
        const char* name;
        TestFunction function;
    };

    constexpr int kMaxTests = 1024;

    // Plain arrays rather than a std::vector: registrars run during static
    // initialisation, before any guarantees about other globals being constructed.
    TestCase g_tests[kMaxTests];
    int g_testCount = 0;
    int g_failuresInTest = 0;
}

TestRegistrar::TestRegistrar(const char* name, TestFunction function) {
    if (g_testCount < kMaxTests) {
        g_tests[g_testCount++] = {name, function};
    }
}

void testFailed(const char* file, int line, const char* expression) {
    printf("  %s(%d): CHECK(%s) failed\n", file, line, expression);
    g_failuresInTest++;
}

int main() {
    int failedTests = 0;
    for (int i = 0; i < g_testCount; i++) {
        g_failuresInTest = 0;
        g_tests[i].function();
        if (g_failuresInTest > 0) {
            printf("FAILED %s\n", g_tests[i].name);
            failedTests++;
        }
    }

    printf("%d test(s), %d failed\n", g_testCount, failedTests);
    return failedTests > 0 ? 1 : 0;
}
