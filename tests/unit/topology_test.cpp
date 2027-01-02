#include <gtest/gtest.h>

#include <array>
#include <utility>

#include "Hash.h"

namespace {

using Tree = std::array<TREESTACK_TREE_NODES, 7>;

Tree FiveTaxonTree()
{
    // Taxon 0 roots the two cherries (1, 2) and (3, 4).
    return {{
        {UNSET, 5, 6, UNSET, nullptr},
        {5, UNSET, UNSET, UNSET, nullptr},
        {5, UNSET, UNSET, UNSET, nullptr},
        {6, UNSET, UNSET, UNSET, nullptr},
        {6, UNSET, UNSET, UNSET, nullptr},
        {0, 1, 2, UNSET, nullptr},
        {0, 3, 4, UNSET, nullptr},
    }};
}

Tree DifferentTopology(Tree tree)
{
    // Swap taxa 2 and 3 between the cherries.
    std::swap(tree[5].right, tree[6].left);
    std::swap(tree[2].parent, tree[3].parent);
    return tree;
}

DataStructure FiveTaxonDimensions()
{
    DataStructure matrix{};
    matrix.n = 5;
    matrix.nsets = matrix.n - 3;
    matrix.mssz = matrix.n - 2;
    matrix.numberofpossiblebranches = 2 * matrix.n - 3;
    matrix.n_threads_getplen = 1;
    matrix.tree_bytes_without_sitestate = tree_bytes_without_sitestate(&matrix);
    return matrix;
}

TEST(TopologyTest, ProducesCanonicalObjectSets)
{
    auto matrix = FiveTaxonDimensions();
    auto tree = FiveTaxonTree();
    EXPECT_EQ("0    2    1   2   \n1    2    3   4   \n",
              MakeHashSet(&matrix, tree.data(), 0));
}

TEST(TopologyTest, HashRecognizesEquivalentChildOrdering)
{
    auto matrix = FiveTaxonDimensions();
    auto original = FiveTaxonTree();
    auto reordered = original;
    std::swap(reordered[0].left, reordered[0].right);
    std::swap(reordered[5].left, reordered[5].right);

    const auto canonical = MakeHashSet(&matrix, original.data(), 0);
    const auto reordered_canonical = MakeHashSet(&matrix, reordered.data(), 0);
    EXPECT_EQ(canonical, reordered_canonical);
    EXPECT_EQ(0, HashComparison(HashSiteSet(canonical), HashSiteSet(reordered_canonical)));

    auto different = DifferentTopology(original);
    const auto different_canonical = MakeHashSet(&matrix, different.data(), 0);
    EXPECT_NE(canonical, different_canonical);
    EXPECT_NE(0, HashComparison(HashSiteSet(canonical), HashSiteSet(different_canonical)));
}

TEST(TopologyTest, HashStackDeduplicatesAndAcceptsTreesAfterClear)
{
    auto matrix = FiveTaxonDimensions();
    auto original = FiveTaxonTree();
    auto different = DifferentTopology(original);
    TREESTACK stack{};

    EXPECT_EQ(1, CompareHashTreeToHashstack(&matrix, &stack, original.data(), 0, LVB_FALSE));
    EXPECT_EQ(0, CompareHashTreeToHashstack(&matrix, &stack, original.data(), 0, LVB_FALSE));
    EXPECT_EQ(1, CompareHashTreeToHashstack(&matrix, &stack, different.data(), 0, LVB_FALSE));
    EXPECT_EQ(2, CountTreestack(stack));

    ClearTreestack(&stack);
    EXPECT_EQ(0, CountTreestack(stack));
    EXPECT_EQ(1, CompareHashTreeToHashstack(&matrix, &stack, original.data(), 0, LVB_FALSE));
    EXPECT_EQ(1, CountTreestack(stack));
    FreeTreestackMemory(&matrix, &stack);
}

} // namespace
