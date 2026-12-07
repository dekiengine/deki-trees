// What the tree generator promises: the same numbers grow the same tree,
// every preset grows, its mesh is well formed and in the parts it says, and a
// tree small on the screen has a cheaper set of leaves that stays inside it.

#include "TreeGenerator.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{

using DekiTrees::GrowTree;
using DekiTrees::kLeafCardIndices;
using DekiTrees::PresetSpec;
using DekiTrees::TreeMesh;
using DekiTrees::TreePreset;
using DekiTrees::TreeSpec;

constexpr TreePreset kPresets[] = { TreePreset::Oak, TreePreset::Aspen, TreePreset::Tupelo, TreePreset::Fir };

TEST(TreeGenerator, EveryPresetGrowsAWellFormedMesh)
{
    for (TreePreset preset : kPresets)
    {
        TreeMesh mesh;
        ASSERT_TRUE(GrowTree(PresetSpec(preset), mesh));
        EXPECT_GT(mesh.woodIndices, 0u);
        EXPECT_GT(mesh.leafIndices, 0u);
        EXPECT_GT(mesh.farLeafIndices, 0u);
        // The crown's hull comes first in the wood, then the trunk and
        // branches, the twigs after.
        EXPECT_GT(mesh.hullIndices, 0u);
        EXPECT_LT(mesh.hullIndices, mesh.limbIndices);
        EXPECT_EQ(mesh.hullIndices % 3, 0u);
        EXPECT_GT(mesh.limbIndices, 0u);
        EXPECT_LE(mesh.limbIndices, mesh.woodIndices);
        EXPECT_EQ(mesh.IndexCount() % 3, 0u);
        EXPECT_EQ(mesh.limbIndices % 3, 0u);
        EXPECT_EQ(mesh.leafIndices % kLeafCardIndices, 0u);
        EXPECT_EQ(mesh.farLeafIndices % kLeafCardIndices, 0u);
        // The far leaves are a good deal fewer.
        EXPECT_LT(mesh.farLeafIndices, mesh.leafIndices / 2);
        for (uint32_t i = 0; i < mesh.IndexCount(); ++i)
        {
            ASSERT_LT(mesh.indices[i], mesh.VertexCount());
        }
        for (uint32_t i = 0; i < mesh.VertexCount(); ++i)
        {
            const Deki3D::VertexPNTC& vertex = mesh.vertices[i];
            ASSERT_TRUE(std::isfinite(vertex.position.x) && std::isfinite(vertex.position.y) &&
                        std::isfinite(vertex.position.z));
            const float length = std::sqrt(vertex.normal.x * vertex.normal.x + vertex.normal.y * vertex.normal.y +
                                           vertex.normal.z * vertex.normal.z);
            ASSERT_NEAR(length, 1.0f, 0.01f);
            // The bounds, which a tree is culled by, hold every corner.
            ASSERT_GE(vertex.position.x, mesh.boundsMin.x);
            ASSERT_GE(vertex.position.y, mesh.boundsMin.y);
            ASSERT_GE(vertex.position.z, mesh.boundsMin.z);
            ASSERT_LE(vertex.position.x, mesh.boundsMax.x);
            ASSERT_LE(vertex.position.y, mesh.boundsMax.y);
            ASSERT_LE(vertex.position.z, mesh.boundsMax.z);
        }
    }
}

TEST(TreeGenerator, ATreeWithTwigsHasThemAfterItsLimbs)
{
    TreeMesh oak;
    ASSERT_TRUE(GrowTree(PresetSpec(TreePreset::Oak), oak));
    EXPECT_LT(oak.limbIndices, oak.woodIndices);
    // A fir's boughs carry its leaves themselves: it has no twigs.
    TreeMesh fir;
    ASSERT_TRUE(GrowTree(PresetSpec(TreePreset::Fir), fir));
    EXPECT_EQ(fir.limbIndices, fir.woodIndices);
}

TEST(TreeGenerator, ATreeIsAboutAsTallAsItsSizeSays)
{
    for (TreePreset preset : kPresets)
    {
        const TreeSpec spec = PresetSpec(preset);
        TreeMesh mesh;
        ASSERT_TRUE(GrowTree(spec, mesh));
        // Its size varies by scaleV, and its leaves stand a little past the last twig.
        EXPECT_GT(mesh.boundsMax.y, (spec.scale - spec.scaleV) * spec.level[0].length * 0.75f);
        EXPECT_LT(mesh.boundsMax.y, (spec.scale + spec.scaleV) * spec.level[0].length * 1.4f);
        // Its foot goes a little into the ground.
        EXPECT_LT(mesh.boundsMin.y, 0.0f);
        EXPECT_GT(mesh.boundsMin.y, -1.5f);
    }
}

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

TEST(TreeGenerator, DetailThinsTheLeavesAndLeavesTheWood)
{
    TreeSpec spec = PresetSpec(TreePreset::Oak);
    TreeMesh full;
    ASSERT_TRUE(GrowTree(spec, full));
    spec.detail = 0.4f;
    TreeMesh thin;
    ASSERT_TRUE(GrowTree(spec, thin));
    EXPECT_EQ(thin.woodIndices, full.woodIndices);
    EXPECT_LT(thin.leafIndices, full.leafIndices * 6 / 10);
    EXPECT_GT(thin.leafIndices, full.leafIndices * 2 / 10);
}

TEST(TreeGenerator, FarLeavesStayInsideTheTreesOutline)
{
    for (TreePreset preset : kPresets)
    {
        const TreeSpec spec = PresetSpec(preset);
        TreeMesh mesh;
        ASSERT_TRUE(GrowTree(spec, mesh));
        // The box round the tree as it draws up close: wood and leaves.
        const uint32_t near = mesh.woodIndices + mesh.leafIndices;
        float low[3] = { 1e9f, 1e9f, 1e9f };
        float high[3] = { -1e9f, -1e9f, -1e9f };
        for (uint32_t i = 0; i < near; ++i)
        {
            const Deki::Vector3& at = mesh.vertices[mesh.indices[i]].position;
            const float place[3] = { at.x, at.y, at.z };
            for (int axis = 0; axis < 3; ++axis)
            {
                low[axis] = std::min(low[axis], place[axis]);
                high[axis] = std::max(high[axis], place[axis]);
            }
        }
        // A far leaf is larger, about a middle drawn into the crown by as
        // much: the tree's outline does not grow as its leaves change.
        const float slack = spec.leafSize * 0.3f;
        for (uint32_t i = near; i < mesh.IndexCount(); ++i)
        {
            const Deki::Vector3& at = mesh.vertices[mesh.indices[i]].position;
            const float place[3] = { at.x, at.y, at.z };
            for (int axis = 0; axis < 3; ++axis)
            {
                ASSERT_GE(place[axis], low[axis] - slack);
                ASSERT_LE(place[axis], high[axis] + slack);
            }
        }
    }
}

TEST(TreeGenerator, TheHullIsInsideTheLeaves)
{
    for (TreePreset preset : kPresets)
    {
        TreeMesh mesh;
        ASSERT_TRUE(GrowTree(PresetSpec(preset), mesh));
        float low[3] = { 1e9f, 1e9f, 1e9f };
        float high[3] = { -1e9f, -1e9f, -1e9f };
        for (uint32_t i = mesh.woodIndices; i < mesh.woodIndices + mesh.leafIndices; ++i)
        {
            const Deki::Vector3& at = mesh.vertices[mesh.indices[i]].position;
            const float place[3] = { at.x, at.y, at.z };
            for (int axis = 0; axis < 3; ++axis)
            {
                low[axis] = std::min(low[axis], place[axis]);
                high[axis] = std::max(high[axis], place[axis]);
            }
        }
        for (uint32_t i = 0; i < mesh.hullIndices; ++i)
        {
            const Deki::Vector3& at = mesh.vertices[mesh.indices[i]].position;
            const float place[3] = { at.x, at.y, at.z };
            for (int axis = 0; axis < 3; ++axis)
            {
                ASSERT_GT(place[axis], low[axis]);
                ASSERT_LT(place[axis], high[axis]);
            }
        }
    }
}

TEST(TreeGenerator, AConiferGrowsWithoutAHull)
{
    TreeSpec spec = PresetSpec(TreePreset::Fir);
    TreeMesh full;
    ASSERT_TRUE(GrowTree(spec, full));
    spec.hull = 0.0f;
    TreeMesh bare;
    ASSERT_TRUE(GrowTree(spec, bare));
    EXPECT_EQ(bare.hullIndices, 0u);
    // The rest of the tree is the same tree.
    EXPECT_EQ(bare.woodIndices, full.woodIndices - full.hullIndices);
    EXPECT_EQ(bare.leafIndices, full.leafIndices);
    EXPECT_EQ(bare.farLeafIndices, full.farLeafIndices);
}

TEST(TreeGenerator, MassesTakeTheCrownsLeavesInsideThem)
{
    TreeSpec spec = PresetSpec(TreePreset::Oak);
    ASSERT_GT(spec.masses, 0);
    TreeMesh massed;
    ASSERT_TRUE(GrowTree(spec, massed));
    spec.masses = 0;
    TreeMesh cards;
    ASSERT_TRUE(GrowTree(spec, cards));
    // The masses are solid; the cards they hide are left out, and the rest
    // are one card where a crown of cards alone has two crossed.
    EXPECT_GT(massed.hullIndices, 0u);
    EXPECT_LT(massed.leafIndices, cards.leafIndices / 2);
    EXPECT_GT(massed.leafIndices, 0u);
    // The wood is the same wood.
    EXPECT_EQ(massed.woodIndices - massed.hullIndices, cards.woodIndices - cards.hullIndices);
}

TEST(TreeGenerator, StylisedTreesAreCheapAndWellFormed)
{
    for (TreePreset preset :
         { TreePreset::Broadleaf, TreePreset::Birch, TreePreset::Poplar, TreePreset::Pine, TreePreset::Maple })
    {
        TreeMesh mesh;
        ASSERT_TRUE(GrowTree(PresetSpec(preset), mesh));
        // The blobs (or tiers) first, then the trunk and limbs; no twigs.
        EXPECT_GT(mesh.hullIndices, 0u);
        EXPECT_LT(mesh.hullIndices, mesh.limbIndices);
        EXPECT_EQ(mesh.limbIndices, mesh.woodIndices);
        EXPECT_GT(mesh.leafIndices, 0u);
        EXPECT_GT(mesh.farLeafIndices, 0u);
        EXPECT_LT(mesh.farLeafIndices, mesh.leafIndices);
        EXPECT_EQ(mesh.leafIndices % kLeafCardIndices, 0u);
        EXPECT_EQ(mesh.farLeafIndices % kLeafCardIndices, 0u);
        // A game's tree: a few hundred triangles up close.
        EXPECT_LT(mesh.IndexCount() / 3, 900u);
        for (uint32_t i = 0; i < mesh.IndexCount(); ++i)
        {
            ASSERT_LT(mesh.indices[i], mesh.VertexCount());
        }
        for (uint32_t i = 0; i < mesh.VertexCount(); ++i)
        {
            const Deki3D::VertexPNTC& vertex = mesh.vertices[i];
            ASSERT_TRUE(std::isfinite(vertex.position.x) && std::isfinite(vertex.position.y) &&
                        std::isfinite(vertex.position.z));
            const float length = std::sqrt(vertex.normal.x * vertex.normal.x + vertex.normal.y * vertex.normal.y +
                                           vertex.normal.z * vertex.normal.z);
            ASSERT_NEAR(length, 1.0f, 0.01f);
        }
        // As tall as its size says, give or take its own variation.
        const TreeSpec spec = PresetSpec(preset);
        EXPECT_GT(mesh.boundsMax.y, (spec.scale - spec.scaleV) * 0.8f);
        EXPECT_LT(mesh.boundsMax.y, (spec.scale + spec.scaleV) * 1.15f);
    }
}

TEST(TreeGenerator, StylisedTreesOfOneSeedAreTheSame)
{
    TreeMesh first;
    TreeMesh second;
    ASSERT_TRUE(GrowTree(PresetSpec(TreePreset::Broadleaf), first));
    ASSERT_TRUE(GrowTree(PresetSpec(TreePreset::Broadleaf), second));
    ASSERT_EQ(first.VertexCount(), second.VertexCount());
    ASSERT_EQ(first.IndexCount(), second.IndexCount());
    EXPECT_EQ(
        std::memcmp(first.vertices.Data(), second.vertices.Data(), first.VertexCount() * sizeof(Deki3D::VertexPNTC)),
        0);
    // The leaf cards are shuffled: the same seed, the same order.
    EXPECT_EQ(std::memcmp(first.indices.Data(), second.indices.Data(), first.IndexCount() * sizeof(uint16_t)), 0);
}

TEST(TreeGenerator, NumbersOutOfRangeGrowTheTreeOfTheNearestInRange)
{
    TreeSpec wild = PresetSpec(TreePreset::Oak);
    wild.scale = -5.0f;
    wild.levels = 9;
    wild.ratio = -1.0f;
    wild.level[0].curveRes = 0;
    wild.level[1].segSplits = -3.0f;
    wild.leafSize = 0.0f;
    wild.detail = 5.0f;
    wild.hull = 9.0f;
    TreeSpec tame = PresetSpec(TreePreset::Oak);
    tame.scale = 0.5f;
    tame.levels = 3;
    tame.ratio = 0.002f;
    tame.level[0].curveRes = 1;
    tame.level[1].segSplits = 0.0f;
    tame.leafSize = 0.02f;
    tame.detail = 1.0f;
    tame.hull = 1.0f;
    TreeMesh grown;
    TreeMesh expected;
    ASSERT_TRUE(GrowTree(wild, grown));
    ASSERT_TRUE(GrowTree(tame, expected));
    ASSERT_EQ(grown.VertexCount(), expected.VertexCount());
    ASSERT_EQ(grown.IndexCount(), expected.IndexCount());
    EXPECT_EQ(std::memcmp(grown.vertices.Data(), expected.vertices.Data(),
                          grown.VertexCount() * sizeof(Deki3D::VertexPNTC)),
              0);
    EXPECT_EQ(std::memcmp(grown.indices.Data(), expected.indices.Data(), grown.IndexCount() * sizeof(uint16_t)), 0);
}

TEST(TreeGenerator, ATreeOfMoreCornersThanAMeshHoldsSaysSo)
{
    // Brought into range, these are the most of everything: a hundred and
    // twenty branches of a hundred and twenty twigs, twelve clusters each,
    // far past the 65535 corners 16-bit indices reach. It says it cannot
    // rather than wrap its indices into a tangle.
    TreeSpec spec;
    spec.scale = -5.0f;
    spec.levels = 9;
    spec.baseSplits = 50;
    spec.level[0].curveRes = 0;
    spec.level[1].branches = 5000;
    spec.level[2].branches = 5000;
    spec.level[1].segSplits = 40.0f;
    spec.leaves = 100000;
    spec.leafSize = 0.0f;
    TreeMesh mesh;
    EXPECT_FALSE(GrowTree(spec, mesh));
}

TEST(TreeGenerator, TheLeafTextureHasLeavesAndGaps)
{
    Deki::Buffer<uint8_t> pixels;
    ASSERT_TRUE(DekiTrees::PaintLeafTexture(pixels));
    const size_t count = static_cast<size_t>(DekiTrees::kLeafTextureSize) * DekiTrees::kLeafTextureSize;
    ASSERT_EQ(pixels.Count(), count);
    size_t covered = 0;
    for (size_t i = 0; i < count; ++i)
    {
        covered += pixels[i] != 0 ? 1 : 0;
    }
    // Between a fifth and three quarters of it is leaf.
    EXPECT_GT(covered, count / 5);
    EXPECT_LT(covered, count * 3 / 4);
    // Its border is empty, so a card's edge never shows.
    const size_t size = DekiTrees::kLeafTextureSize;
    for (size_t i = 0; i < size; ++i)
    {
        EXPECT_EQ(pixels[i], 0) << "top, " << i;
        EXPECT_EQ(pixels[count - 1 - i], 0) << "bottom, " << i;
        EXPECT_EQ(pixels[i * size], 0) << "left, " << i;
        EXPECT_EQ(pixels[i * size + size - 1], 0) << "right, " << i;
    }
}

}  // namespace
