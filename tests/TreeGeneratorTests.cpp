// What the grower promises whatever its mesh is made of: the same numbers
// grow the same tree, another seed another, and the most the sliders allow
// still grows. The model's equations are
// TreeEquationsTests'.

#include "TreeGenerator.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>

namespace
{

using DekiTrees::GrowTree;
using DekiTrees::PresetSpec;
using DekiTrees::TreeMesh;
using DekiTrees::TreePreset;
using DekiTrees::TreeSpec;

TEST(TreeGenerator, TheSameNumbersGrowTheSameTree)
{
    TreeMesh first;
    TreeMesh second;
    ASSERT_TRUE(GrowTree(PresetSpec(TreePreset::Oak), first));
    ASSERT_TRUE(GrowTree(PresetSpec(TreePreset::Oak), second));
    ASSERT_EQ(first.VertexCount(), second.VertexCount());
    ASSERT_EQ(first.IndexCount(), second.IndexCount());
    EXPECT_EQ(
        std::memcmp(first.vertices.Data(), second.vertices.Data(), first.VertexCount() * sizeof(Deki3D::VertexPNTC)),
        0);
    EXPECT_EQ(std::memcmp(first.indices.Data(), second.indices.Data(), first.IndexCount() * sizeof(uint32_t)), 0);
}

TEST(TreeGenerator, AnotherSeedGrowsAnotherTree)
{
    TreeSpec spec = PresetSpec(TreePreset::Oak);
    TreeMesh first;
    ASSERT_TRUE(GrowTree(spec, first));
    spec.seed += 1;
    TreeMesh second;
    ASSERT_TRUE(GrowTree(spec, second));
    const bool same = first.VertexCount() == second.VertexCount() &&
                      std::memcmp(first.vertices.Data(), second.vertices.Data(),
                                  first.VertexCount() * sizeof(Deki3D::VertexPNTC)) == 0;
    EXPECT_FALSE(same);
}

// The most the sliders allow is far more corners than 16-bit indices name:
// the tree still grows, and every index names one of its corners.
TEST(TreeGenerator, TheMostTheSlidersAllowGrows)
{
    TreeSpec spec = PresetSpec(TreePreset::Oak);
    spec.levels = 3;
    spec.leaves = 12;
    for (DekiTrees::StemLevel& level : spec.level)
    {
        level.branches = 120;
        level.curveRes = 12;
    }
    TreeMesh tree;
    ASSERT_TRUE(GrowTree(spec, tree));
    EXPECT_GT(tree.VertexCount(), 65536u);
    uint32_t highest = 0;
    for (uint32_t i = 0; i < tree.IndexCount(); ++i)
    {
        highest = std::max(highest, tree.indices.Data()[i]);
    }
    EXPECT_LT(highest, tree.VertexCount());
}

}  // namespace
