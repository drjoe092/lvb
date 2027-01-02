#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <limits>
#include <memory>
#include <string>
#include <unistd.h>

#include "LVB.h"

namespace {

template <class T>
using Allocation = std::unique_ptr<T, decltype(&std::free)>;

TEST(AllocationTest, AllocatesWritableStorageAndHandlesZeroBytes)
{
    EXPECT_EQ(nullptr, alloc(0, "zero-byte array"));

    constexpr size_t num_longs = 1000000;
    Allocation<long> longs(static_cast<long *>(alloc(num_longs * sizeof(long), "long array")), std::free);
    ASSERT_NE(nullptr, longs.get());
    std::fill_n(longs.get(), num_longs, 1L);
    EXPECT_EQ(1, longs.get()[num_longs - 1]);
    longs.reset();

    constexpr size_t num_chars = 70000;
    Allocation<char> chars(static_cast<char *>(alloc(num_chars, "char array")), std::free);
    ASSERT_NE(nullptr, chars.get());
    std::fill_n(chars.get(), num_chars, 'X');
    EXPECT_EQ('X', chars.get()[num_chars - 1]);
}

TEST(AllocationTest, RepeatedlyAllocatesAndCopiesStrings)
{
    const std::string expected(120, '@');
    const auto bytes = expected.size() + 1;
    for (int iteration = 0; iteration < 50000; ++iteration)
    {
        Allocation<char> original(static_cast<char *>(alloc(bytes, "test string")), std::free);
        ASSERT_NE(nullptr, original.get());
        std::fill_n(original.get(), expected.size(), '@');
        original.get()[expected.size()] = '\0';
        ASSERT_STREQ(expected.c_str(), original.get()) << "Iteration " << iteration;

        Allocation<char> copy(static_cast<char *>(alloc(bytes, "test string copy")), std::free);
        ASSERT_NE(nullptr, copy.get());
        std::strcpy(copy.get(), original.get());
        original.reset();
        ASSERT_STREQ(expected.c_str(), copy.get()) << "Iteration " << iteration;
    }
}

TEST(StringTest, FindsFirstNonWhitespace)
{
    const char no_space[] = "\b\a!\"$%^&*()_+NO_SPACE+IN$HERE!@#~'";
    const char leading_space[] = "\v\t\r\n \f\aHello Goodbye \n";

    EXPECT_EQ(nullptr, nextnonwspc(""));
    EXPECT_EQ(no_space, nextnonwspc(no_space));
    EXPECT_EQ(leading_space + 6, nextnonwspc(leading_space));
}

TEST(StringTest, ConvertsToUppercaseInPlace)
{
    const char expected[] = "ASDFGHJZJKL\t \n!,;:@!-X";
    char upper[] = "ASDFGHJZJKL\t \n!,;:@!-X";
    char mixed[] = "asdfgHjzjkl\t \n!,;:@!-x";
    char empty[] = "";

    EXPECT_EQ(upper, supper(upper));
    EXPECT_STREQ(expected, upper);
    EXPECT_EQ(mixed, supper(mixed));
    EXPECT_STREQ(expected, mixed);
    EXPECT_EQ(empty, supper(empty));
    EXPECT_STREQ("", empty);
}

void CheckRandomValues(int seed)
{
    constexpr long upper = 20000;
    SCOPED_TRACE("RNG seed " + std::to_string(seed));
    rinit(seed);
    const long first = randpint(upper);
    ASSERT_GE(first, 0);
    ASSERT_LE(first, upper);

    bool varied = false;
    for (int iteration = 0; iteration < 5000000; ++iteration)
    {
        const long value = randpint(upper);
        ASSERT_GE(value, 0) << "Iteration " << iteration;
        ASSERT_LE(value, upper) << "Iteration " << iteration;
        varied |= value != first;
    }
    EXPECT_TRUE(varied);
}

TEST(RandomTest, GeneratesVariedValuesWithinInclusiveBounds)
{
    CheckRandomValues(12345);
}

TEST(RandomTest, GeneratesVariedValuesWithAClockSeed)
{
    const auto now = std::time(nullptr);
    ASSERT_NE(static_cast<std::time_t>(-1), now);
    const auto seed = static_cast<unsigned long>(now) % (1UL + MAX_SEED);
    CheckRandomValues(static_cast<int>(seed));
}

// Send stdout to GoogleTest's death-test capture and discard the child's stderr.
void CaptureDiagnosticStdout()
{
    // Flush startup output before redirecting stdout in a re-executed child.
    if (std::fflush(stdout) == EOF || dup2(STDERR_FILENO, STDOUT_FILENO) == -1)
        _exit(125);

    const int discarded_stderr = open("/dev/null", O_WRONLY);
    if (discarded_stderr == -1 || dup2(discarded_stderr, STDERR_FILENO) == -1)
        _exit(125);
    close(discarded_stderr);
}

TEST(DiagnosticDeathTest, CrashFormatsMessageAndExits)
{
    EXPECT_EXIT({
        CaptureDiagnosticStdout();
        crash("%ld is causing trouble", 32447881L);
    }, ::testing::ExitedWithCode(EXIT_FAILURE), "FATAL ERROR: 32447881 is causing trouble\n");
}

TEST(DiagnosticDeathTest, ScreamFormatsMessageAndReturns)
{
    EXPECT_EXIT({
        CaptureDiagnosticStdout();
        scream("%d %d %d %d %d %d %d %s!", 1, 2, 3, 4, 5, 6, 7, "TEST%STRING%GOES%d%d%dHERE");
        std::puts("returned!");
        std::exit(EXIT_SUCCESS);
    }, ::testing::ExitedWithCode(EXIT_SUCCESS), "^ERROR: 1 2 3 4 5 6 7 TEST%STRING%GOES%d%d%dHERE!\nreturned!\n$");
}

TEST(MathDeathTest, ExpRejectsOverflow)
{
    EXPECT_EXIT({
        CaptureDiagnosticStdout();
        errno = 0;
        exp_wrapper(std::numeric_limits<double>::max());
    }, ::testing::ExitedWithCode(EXIT_FAILURE),
       "FATAL ERROR: internal error detected in function exp_wrapper\\(\\):\nrange error");
}

TEST(MathDeathTest, ExpRejectsUnderflow)
{
    EXPECT_EXIT({
        CaptureDiagnosticStdout();
        errno = 0;
        exp_wrapper(-std::numeric_limits<double>::max());
    }, ::testing::ExitedWithCode(EXIT_FAILURE),
       "FATAL ERROR: internal error detected in function exp_wrapper\\(\\):\nunderflow");
}

TEST(MathDeathTest, LogRejectsNegativeNumbers)
{
    EXPECT_EXIT({
        CaptureDiagnosticStdout();
        log_wrapper(-1);
    }, ::testing::ExitedWithCode(EXIT_FAILURE),
       "FATAL ERROR: internal error detected in function log_wrapper\\(\\):\ndomain error");
}

TEST(MathDeathTest, PowRejectsZeroToThePowerOfZero)
{
    EXPECT_EXIT({
        CaptureDiagnosticStdout();
        pow_wrapper(0, 0);
    }, ::testing::ExitedWithCode(EXIT_FAILURE),
       "FATAL ERROR: internal error detected in function pow_wrapper\\(\\):\ndomain error");
}

TEST(MathDeathTest, PowRejectsFractionalExponentForNegativeBase)
{
    EXPECT_EXIT({
        CaptureDiagnosticStdout();
        pow_wrapper(-3, 1.5);
    }, ::testing::ExitedWithCode(EXIT_FAILURE),
       "FATAL ERROR: internal error detected in function pow_wrapper\\(\\):\ndomain error");
}

} // namespace
