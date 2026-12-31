/*
 * test.h - A minimal test harness: TEST() defines a test, CHECK() asserts inside one.
 *
 * Deliberately tiny and dependency-free. Every TEST registers itself; the runner
 * (testmain.cpp) runs them all, reports failed CHECKs with file and line, and exits
 * with 1 if anything failed, which is what CTest looks at.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

using TestFunction = void (*)();

// Adds a test to the list the runner goes through.
struct TestRegistrar {
    TestRegistrar(const char* name, TestFunction function);
};

// Records a failed CHECK in the test that is running.
void testFailed(const char* file, int line, const char* expression);

#define TEST(name)                                           \
    static void name();                                      \
    static const TestRegistrar name##Registrar(#name, name); \
    static void name()

#define CHECK(expression)                                \
    do {                                                 \
        if (!(expression)) {                             \
            testFailed(__FILE__, __LINE__, #expression); \
        }                                                \
    } while (0)
