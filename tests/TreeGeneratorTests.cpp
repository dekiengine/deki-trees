// What the grower promises whatever its mesh is made of: the same numbers
// grow the same tree, and another seed another. The model's equations are
// TreeEquationsTests'.

#include "TreeGenerator.h"

#include <gtest/gtest.h>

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
    EXPECT_EQ(std::memcmp(first.indices.Data(), second.indices.Data(), first.IndexCount() * sizeof(uint16_t)), 0);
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

}  // namespace
