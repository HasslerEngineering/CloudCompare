#pragma once

// Minimal self-registering test runner. Deliberately dependency-free (no Qt, no external test
// framework) so this executable only needs to link CCCoreLib -- same pattern as SeededPlane's and
// TrimRelations' own TestRunner.h (kept as independent copies per module, not shared, per this
// repo's existing precedent -- see projectPlan.md T10).

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

struct TestFailure
{
	std::string message;
};

namespace test_runner_detail
{
	struct TestCase
	{
		std::string name;
		std::function<void()> run;
	};

	inline std::vector<TestCase>& registry()
	{
		static std::vector<TestCase> instance;
		return instance;
	}

	struct Registrar
	{
		Registrar(const std::string& name, std::function<void()> run)
		{
			registry().push_back({ name, std::move(run) });
		}
	};
}

//! Registers a test case. Body must throw TestFailure (via CHECK) to signal a failed assertion.
#define TEST_CASE(name)                                                                     \
	static void name();                                                                      \
	static test_runner_detail::Registrar registrar_##name(#name, name);                      \
	static void name()

//! Fails the current test case with `message` if `condition` is false.
#define CHECK(condition, message)                                                            \
	do                                                                                        \
	{                                                                                         \
		if (!(condition))                                                                    \
		{                                                                                     \
			std::ostringstream oss;                                                          \
			oss << message << " (failed: " #condition ", " __FILE__ ":" << __LINE__ << ")";   \
			throw TestFailure{ oss.str() };                                                   \
		}                                                                                      \
	} while (false)

inline int runAllTests()
{
	int failureCount = 0;

	for (const test_runner_detail::TestCase& test : test_runner_detail::registry())
	{
		try
		{
			test.run();
			std::cout << "[PASS] " << test.name << "\n";
		}
		catch (const TestFailure& failure)
		{
			std::cout << "[FAIL] " << test.name << ": " << failure.message << "\n";
			++failureCount;
		}
		catch (const std::exception& e)
		{
			std::cout << "[FAIL] " << test.name << ": unexpected exception: " << e.what() << "\n";
			++failureCount;
		}
	}

	std::cout << (test_runner_detail::registry().size() - failureCount) << "/"
	           << test_runner_detail::registry().size() << " tests passed\n";

	return failureCount == 0 ? 0 : 1;
}
