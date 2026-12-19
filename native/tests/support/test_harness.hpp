#pragma once

#include <exception>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

// Deliberately small: registration, checks with values, and a filter argument.
// The Qt layers use Qt Test instead.
namespace d50::testing {

struct TestCase {
    const char* name;
    std::function<void()> run;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> cases;
    return cases;
}

struct Registration {
    Registration(const char* name, std::function<void()> run) { registry().push_back({name, std::move(run)}); }
};

inline int& failure_count() {
    static int count = 0;
    return count;
}

class RequirementFailed : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

template <typename T>
std::string printable(const T& value) {
    if constexpr (std::is_enum_v<T>) {
        return std::to_string(static_cast<long long>(value));
    } else if constexpr (requires(std::ostringstream& stream) { stream << value; }) {
        std::ostringstream stream;
        stream << value;
        return stream.str();
    } else {
        return "<value>";
    }
}

inline void report(const char* file, const int line, const std::string& text) {
    ++failure_count();
    std::cerr << file << ':' << line << ": " << text << '\n';
}

template <typename Actual, typename Expected>
void check_equal(const char* file, const int line, const char* text, const Actual& actual, const Expected& expected) {
    if (actual == expected) return;
    report(file, line, std::string(text) + "\n    actual:   " + printable(actual) + "\n    expected: " +
                           printable(expected));
}

inline int run_all(const int argc, char** argv) {
    const std::string_view filter = argc > 1 ? argv[1] : "";
    int executed = 0;
    for (const auto& test : registry()) {
        if (std::string_view(test.name).find(filter) == std::string_view::npos) continue;
        ++executed;
        const int failures_before = failure_count();
        try {
            test.run();
        } catch (const RequirementFailed&) {
            // Already reported.
        } catch (const std::exception& error) {
            report(test.name, 0, std::string("unexpected exception: ") + error.what());
        }
        std::cout << (failure_count() == failures_before ? "ok      " : "FAILED  ") << test.name << '\n';
    }
    std::cout << executed << " tests, " << failure_count() << " failed checks\n";
    return executed == 0 || failure_count() != 0 ? 1 : 0;
}

}  // namespace d50::testing

#define D50_CONCAT_INNER(a, b) a##b
#define D50_CONCAT(a, b) D50_CONCAT_INNER(a, b)

#define TEST(name)                                                                      \
    static void D50_CONCAT(test_, __LINE__)();                                          \
    static const ::d50::testing::Registration D50_CONCAT(registration_, __LINE__){      \
        name, &D50_CONCAT(test_, __LINE__)};                                            \
    static void D50_CONCAT(test_, __LINE__)()

#define CHECK(condition)                                                                \
    do {                                                                                \
        if (!(condition)) ::d50::testing::report(__FILE__, __LINE__, "CHECK(" #condition ")"); \
    } while (false)

#define CHECK_EQUAL(actual, expected)                                                   \
    ::d50::testing::check_equal(__FILE__, __LINE__, #actual " == " #expected, (actual), (expected))

#define REQUIRE(condition)                                                              \
    do {                                                                                \
        if (!(condition)) {                                                             \
            ::d50::testing::report(__FILE__, __LINE__, "REQUIRE(" #condition ")");      \
            throw ::d50::testing::RequirementFailed("requirement failed");              \
        }                                                                               \
    } while (false)

#define CHECK_THROWS(expression, exception_type)                                        \
    do {                                                                                \
        bool thrown = false;                                                            \
        try {                                                                           \
            static_cast<void>(expression);                                              \
        } catch (const exception_type&) {                                               \
            thrown = true;                                                              \
        }                                                                               \
        if (!thrown) ::d50::testing::report(__FILE__, __LINE__, #expression " did not throw"); \
    } while (false)
