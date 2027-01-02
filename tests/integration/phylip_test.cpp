#include <gtest/gtest.h>

#include <initializer_list>
#include <string>

#include "LVB.h"

namespace {

struct Sequence
{
    const char *name;
    const char *bases;
};

// The legacy interleaved and sequential fixtures use the same PHYLIP example.
const std::initializer_list<Sequence> example_sequences = {
    {"Turkey", "AAGCTNGGGCATTTCAGGGTGAGCCCGGGCAATACAGGGTAT"},
    {"Salmo gair", "AAGCCTTGGCAGTGCAGGGTGAGCCGTGGCCGGGCACGGTAT"},
    {"H. Sapiens", "ACCGGTTGGCCGTTCAGGGTACAGGTTGGCCGTTCAGGGTAA"},
    {"Chimp", "AAACCCTTGCCGTTACGCTTAAACCGAGGCCGGGACACTCAT"},
    {"Gorilla", "AAACCCTTGCCGGTACGCTTAAACCATTGCCGGTACGCTTAA"},
};

const std::initializer_list<Sequence> single_line_sequences = {
    {"Archaeopt", "CGATGCTTACCGC"},
    {"Hesperorni", "CGTTACTCGTTGT"},
    {"Baluchithe", "TAATGTTAATTGT"},
    {"B. virgini", "TAATGTTCGTTGT"},
    {"Brontosaur", "CAAAACCCATCAT"},
    {"B.subtilis", "GGCAGCCAATCAC"},
};

std::string Fixture(const char *legacy_case)
{
    return std::string("test/src/COMMON/") + legacy_case + "/infile";
}

struct ParsedAlignment
{
    DataStructure matrix{};
    ~ParsedAlignment() { rowfree(&matrix); }
};

void CheckAlignment(const DataStructure &matrix, long sites, std::initializer_list<Sequence> expected)
{
    ASSERT_EQ(static_cast<long>(expected.size()), matrix.n);
    ASSERT_EQ(sites, matrix.m);

    size_t index = 0;
    for (const auto &sequence : expected)
    {
        SCOPED_TRACE(index);
        EXPECT_STREQ(sequence.name, matrix.rowtitle[index]);
        EXPECT_STREQ(sequence.bases, matrix.row[index]);
        ++index;
    }
}

void ReadAndCheckAlignment(const char *legacy_case, long sites, std::initializer_list<Sequence> expected)
{
    auto path = Fixture(legacy_case);
    ParsedAlignment parsed;
    phylip_dna_matrin(path.data(), FORMAT_PHYLIP, &parsed.matrix);
    CheckAlignment(parsed.matrix, sites, expected);
}

TEST(PhylipIntegrationTest, ReadsInterleavedAlignment)
{
    ReadAndCheckAlignment("test_lib_phylip_dna_matrin_interleaved", 42, example_sequences);
}

TEST(PhylipIntegrationTest, ReadsSequentialAlignment)
{
    ReadAndCheckAlignment("test_lib_phylip_dna_matrin_sequential", 42, example_sequences);
}

TEST(PhylipIntegrationTest, ReadsSingleLineSequencesTwice)
{
    for (int read = 0; read < 2; ++read)
    {
        SCOPED_TRACE(read);
        ReadAndCheckAlignment("test_lib_phylip_dna_matrin_simple", 13, single_line_sequences);
    }
}

TEST(PhylipIntegrationTest, KeepsTwoReadsOfTheSameAlignmentAlive)
{
    auto path = Fixture("test_lib_phylip_dna_matrin_simple");
    ParsedAlignment first;
    ParsedAlignment second;
    phylip_dna_matrin(path.data(), FORMAT_PHYLIP, &first.matrix);
    phylip_dna_matrin(path.data(), FORMAT_PHYLIP, &second.matrix);

    {
        SCOPED_TRACE("first alignment after second read");
        CheckAlignment(first.matrix, 13, single_line_sequences);
    }
    {
        SCOPED_TRACE("second alignment");
        CheckAlignment(second.matrix, 13, single_line_sequences);
    }
}

TEST(PhylipIntegrationTest, ReadsDimensionsTwice)
{
    auto path = Fixture("test_lib_phylip_mat_dims_in");
    for (int read = 0; read < 2; ++read)
    {
        SCOPED_TRACE(read);
        long taxa = 0;
        long sites = 0;
        int max_name_length = 0;
        phylip_mat_dims_in(path.data(), FORMAT_PHYLIP, &taxa, &sites, &max_name_length);
        EXPECT_EQ(10, taxa);
        EXPECT_EQ(63, sites);
    }
}

} // namespace
