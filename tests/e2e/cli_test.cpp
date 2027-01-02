#include <gtest/gtest.h>

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;

[[noreturn]] void SystemError(const char *operation)
{
    throw std::system_error(errno, std::generic_category(), operation);
}

struct TemporaryDirectory
{
    fs::path path;

    TemporaryDirectory()
    {
        auto pattern = (fs::temp_directory_path() / "lvb-test-XXXXXX").string();
        if (mkdtemp(pattern.data()) == nullptr)
            SystemError("mkdtemp");
        path = pattern;
    }

    ~TemporaryDirectory()
    {
        std::error_code error;
        fs::remove_all(path, error);
    }
};

std::string ReadFile(const fs::path &file)
{
    std::ifstream input(file);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

struct CliResult
{
    int status = 0;
    bool timed_out = false;
    std::string out;
    std::string err;
};

bool RedirectOutput(const char *file, int target)
{
    const int descriptor = open(file, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (descriptor < 0)
        return false;
    if (descriptor == target)
        return true;
    const bool redirected = dup2(descriptor, target) != -1;
    close(descriptor);
    return redirected;
}

CliResult RunLvb(const fs::path &directory, std::vector<std::string> args)
{
    const char *configured = std::getenv("LVB_EXECUTABLE");
    auto executable = fs::absolute(configured ? configured : "lvb").string();
    std::vector<char *> argv;
    argv.push_back(executable.data());
    for (auto &arg : args)
        argv.push_back(arg.data());
    argv.push_back(nullptr);

    const pid_t child = fork();
    if (child < 0)
        SystemError("fork");
    if (child == 0)
    {
        if (chdir(directory.c_str()) != 0 || !RedirectOutput("stdout", STDOUT_FILENO) ||
            !RedirectOutput("stderr", STDERR_FILENO))
            _exit(125);
        execv(executable.c_str(), argv.data());
        _exit(126);
    }

    CliResult result;
    const auto deadline = std::chrono::steady_clock::now() + 120s;
    while (true)
    {
        const auto waited = waitpid(child, &result.status, WNOHANG);
        if (waited == child)
            break;
        if (waited < 0 && errno != EINTR)
            SystemError("waitpid");
        if (std::chrono::steady_clock::now() >= deadline)
        {
            result.timed_out = true;
            if (kill(child, SIGKILL) != 0 && errno != ESRCH)
                SystemError("kill");
            pid_t reaped;
            do
            {
                reaped = waitpid(child, &result.status, 0);
            } while (reaped < 0 && errno == EINTR);
            if (reaped < 0)
                SystemError("waitpid after timeout");
            break;
        }
        std::this_thread::sleep_for(10ms);
    }

    result.out = ReadFile(directory / "stdout");
    result.err = ReadFile(directory / "stderr");
    return result;
}

std::optional<std::string> ReportedValue(const std::string &output, std::string_view label)
{
    std::istringstream lines(output);
    std::string line;
    while (std::getline(lines, line))
    {
        const auto start = line.find_first_not_of(" \t");
        if (start != std::string::npos && line.compare(start, label.size(), label) == 0)
            return line.substr(start + label.size());
    }
    return std::nullopt;
}

std::optional<long> ReportedNumber(const std::string &output, std::string_view label)
{
    const auto field = ReportedValue(output, label);
    if (!field)
        return std::nullopt;

    std::istringstream value(*field);
    long number;
    if ((value >> number) && (value >> std::ws).eof())
        return number;
    return std::nullopt;
}

TEST(CliOutputTest, RequiresACompleteIntegerField)
{
    EXPECT_EQ(1, ReportedNumber("  Tree score: 1 \t\n", "Tree score:"));
    EXPECT_EQ(std::nullopt, ReportedNumber("  Tree score: 1junk\n", "Tree score:"));
    EXPECT_EQ(std::nullopt, ReportedNumber("  Topologies recovered: 1 2\n", "Topologies recovered:"));
}

struct CliCase
{
    const char *name;
    const char *fixture;
    std::vector<std::string> args;
    long score = -1;
    long topologies = -1;
    int threads_in_banner = 0;
    const char *diagnostic = nullptr;
    bool use_default_seed = false;
};

// Cases that share an alignment use the same read-only legacy fixture.
const CliCase cases[] = {
    {"MatrixClustalFormat", "test_matrix_format", {"-f", "clustal"},
     -1, -1, 0, "FATAL ERROR: Zero sequences were read"},
    {"MatrixClustalLength", "test_matrix_clustal_length", {"-f", "clustal"}, 18},
    {"MatrixFastaFormat", "test_matrix_fasta_format", {"-f", "fasta"},
     -1, -1, 0, "FATAL ERROR: Zero sequences were read"},
    {"MatrixFastaLength", "test_matrix_fasta_length", {"-f", "fasta"}, 9},
    {"MatrixFilename", nullptr, {}, -1, -1, 0, "FATAL ERROR: File doesn't exist: infile"},
    {"MatrixFormat", "test_matrix_format", {}, -1, -1, 0, "FATAL ERROR: Some problem reading the file"},
    {"MatrixNexusFormat", "test_matrix_format", {"-f", "nexus"},
     -1, -1, 0, "FATAL ERROR: Some problem reading the file"},
    {"MatrixNexusLength", "test_matrix_nexus_length", {"-f", "nexus"}, 9},
    {"MatrixPhylipFormat", "test_matrix_fasta_format", {},
     -1, -1, 0, "FATAL ERROR: Some problem reading the file"},
    {"MatrixPhylipLength", "test_matrix_phylip_length", {}, 9},
    {"MinimumSitesAfterFiltering", "test_min_m", {},
     -1, -1, 0, "FATAL ERROR: after constant columns are ignored"},
    {"MissingSequences", "test_min_m_2", {},
     -1, -1, 0, "FATAL ERROR: The file has a different number of sequences"},
    {"MinimumTaxa", "test_min_n", {}, -1, -1, 0, "FATAL ERROR: The data matrix must have at least 5 sequences"},
    {"TreeLength1", "test_treelength_1", {}, 1},
    {"TreeLength1Thread2", "test_treelength_1", {"-p", "2"}, 1, -1, 2},
    {"TreeLength2", "test_treelength_2", {}, 5},
    {"TreeLength2A1", "test_treelength_2", {"-a1"}, 5},
    {"TreeLength2A2", "test_treelength_2", {"-a2"}, 5},
    {"TreeLength2Thread2", "test_treelength_2", {"-p", "2"}, 5},
    {"TreeLength3", "test_treelength_3", {}, 4},
    {"TreeLength3Thread2", "test_treelength_3", {"-p", "2"}, 4, -1, 2},
    {"TreeLength4", "test_treelength_4", {}, 9},
    {"TreeLength4Thread2", "test_treelength_4", {"-p", "2"}, 9},
    {"TreeLength5Thread2", "test_treelength_5_thread_2", {"-s", "509739986", "-p", "2"}, 1846, -1, 2},
    {"TreeLength6Thread2", "test_treelength_6_thread_2", {"-p", "2", "-s", "509739986"}, 1628, -1, 2},
    {"TreeLength6Thread3", "test_treelength_6_thread_3", {"-p", "3", "-s", "465380177"}, 297, -1, 3},
    {"TreeLength7Thread2", "test_treelength_7_thread_2", {"-p", "2"}, 1006},
    {"TreesRecovered1", "test_treelength_1", {}, -1, 15},
    {"TreesRecovered2", "test_treelength_2", {}, -1, 3},
    {"TreesRecovered3", "test_treelength_3", {}, -1, 1},
    {"TreesRecovered4", "test_treelength_4", {}, -1, 105},
    {"TreesRecovered6", "test_treelength_6_thread_2", {"-s", "509739986"}, -1, 1},
    {"TreesRecovered7", "test_treelength_7_thread_2", {}, -1, 1},
};

bool HasExplicitSeed(const CliCase &test)
{
    return std::find(test.args.begin(), test.args.end(), "-s") != test.args.end();
}

std::vector<CliCase> DefaultSeedCases()
{
    std::vector<CliCase> result;
    for (auto test : cases)
    {
        if (!test.diagnostic && !HasExplicitSeed(test))
        {
            test.use_default_seed = true;
            result.push_back(std::move(test));
        }
    }
    return result;
}

bool Consume(std::string_view &input, char token)
{
    if (input.empty() || input.front() != token)
        return false;
    input.remove_prefix(1);
    return true;
}

// LVB prints binary subtrees below a three-way root with no branch lengths.
bool ParseSubtree(std::string_view &input, long &leaves)
{
    if (Consume(input, '('))
        return ParseSubtree(input, leaves) && Consume(input, ',') &&
               ParseSubtree(input, leaves) && Consume(input, ')');

    const auto end = input.find_first_of("(),;:");
    if (end == std::string_view::npos || input.substr(0, end).find_first_not_of(" \t") == std::string_view::npos)
        return false;
    ++leaves;
    input.remove_prefix(end);
    return true;
}

void CheckTreeOutput(const fs::path &path, long topologies, long taxa)
{
    std::ifstream trees(path);
    ASSERT_TRUE(trees.is_open()) << path;
    long count = 0;
    std::string line;
    while (std::getline(trees, line))
    {
        SCOPED_TRACE("Tree " + std::to_string(count + 1));
        std::string_view tree(line);
        long leaves = 0;
        ASSERT_TRUE(Consume(tree, '(') && ParseSubtree(tree, leaves) && Consume(tree, ',') &&
                    ParseSubtree(tree, leaves) && Consume(tree, ',') && ParseSubtree(tree, leaves) &&
                    Consume(tree, ')') && Consume(tree, ';') && tree.empty()) << line;
        EXPECT_EQ(taxa, leaves);
        ++count;
    }
    EXPECT_EQ(topologies, count);
}

void CheckLogOutput(const fs::path &path, long score, long topologies)
{
    std::ifstream log(path);
    ASSERT_TRUE(log.is_open()) << path;
    std::string line;
    ASSERT_TRUE(std::getline(log, line));
    EXPECT_EQ("Implementation\tRearrangements\tTopologies\tScore\tRuntime", line);
    ASSERT_TRUE(std::getline(log, line));
    std::istringstream row(line);
    std::vector<std::string> fields;
    std::string field;
    while (std::getline(row, field, '\t'))
        fields.push_back(field);
    ASSERT_EQ(5u, fields.size());
    EXPECT_EQ(std::to_string(topologies), fields[2]);
    EXPECT_EQ(std::to_string(score), fields[3]);
    EXPECT_FALSE(std::getline(log, line));
}

class CliEndToEndTest : public ::testing::TestWithParam<CliCase> {};

TEST_P(CliEndToEndTest, MatchesLegacyExpectation)
{
    const auto &test = GetParam();
    const TemporaryDirectory work;
    if (test.fixture)
        fs::copy_file(fs::path("test/src/COMMON") / test.fixture / "infile", work.path / "infile");

    auto args = test.args;
    if (!test.diagnostic && !test.use_default_seed && !HasExplicitSeed(test))
        args.insert(args.end(), {"-s", "509739986"});

    const auto result = RunLvb(work.path, args);
    SCOPED_TRACE("stdout:\n" + result.out + "\nstderr:\n" + result.err);
    ASSERT_FALSE(result.timed_out) << "LVB exceeded the 120-second timeout";
    ASSERT_TRUE(WIFEXITED(result.status)) << "Wait status " << result.status;

    if (test.diagnostic)
    {
        EXPECT_EQ(EXIT_FAILURE, WEXITSTATUS(result.status));
        EXPECT_NE(std::string::npos, result.out.find(test.diagnostic));
        auto output = result.out + result.err;
        std::transform(output.begin(), output.end(), output.begin(),
                       [](unsigned char c) { return std::tolower(c); });
        EXPECT_EQ(std::string::npos, output.find("assertion"));
        return;
    }

    ASSERT_EQ(EXIT_SUCCESS, WEXITSTATUS(result.status));
    const auto score = ReportedNumber(result.out, "Tree score:");
    const auto topologies = ReportedNumber(result.out, "Topologies recovered:");
    ASSERT_TRUE(score.has_value()) << "Expected an integer Tree score";
    ASSERT_TRUE(topologies.has_value()) << "Expected an integer Topologies recovered";

    const auto dimensions = ReportedValue(result.out, "MSA size:");
    ASSERT_TRUE(dimensions.has_value());
    std::istringstream size(*dimensions);
    long taxa, sites;
    char separator;
    ASSERT_TRUE((size >> taxa >> separator >> sites) && separator == 'x' && (size >> std::ws).eof())
        << *dimensions;
    EXPECT_GT(*topologies, 0);
    if (test.score >= 0)
        EXPECT_EQ(test.score, *score);
    if (test.topologies >= 0)
        EXPECT_EQ(test.topologies, *topologies);
    if (test.threads_in_banner)
        EXPECT_EQ(test.threads_in_banner, ReportedNumber(result.out, "PThreads:"));

    CheckTreeOutput(work.path / "outtree", *topologies, taxa);
    CheckLogOutput(work.path / "logfile.tsv", *score, *topologies);
}

INSTANTIATE_TEST_SUITE_P(LegacyCli, CliEndToEndTest, ::testing::ValuesIn(cases),
                        [](const auto &info) { return info.param.name; });

INSTANTIATE_TEST_SUITE_P(DefaultSeedCli, CliEndToEndTest, ::testing::ValuesIn(DefaultSeedCases()),
                        [](const auto &info) { return info.param.name; });

} // namespace
