#pragma once

#include "DekiTreesAPI.h"
#include "TreeGenerator.h"

#include "deki-3d/Mesh3D.h"
#include "deki-3d/MeshSourceComponent.h"

#include <deki/Color.h>
#include <deki/providers/Buffer.h>
#include <deki/reflection/Property.h>

namespace DekiTrees
{

DEKI_CATEGORY("3D")
DEKI_DISPLAY_NAME("Tree")
DEKI_DESCRIPTION("Grows a tree: a trunk, its branches, their twigs and leaves. The Mesh on the same object draws it.")
class DEKI_TREES_API TreeComponent : public Deki3D::MeshSourceComponent
{
public:
    DEKI_TOOLTIP("A ready-made tree. Custom grows it from the numbers below, which start as the oak's.")
    DEKI_EXPORT
    TreePreset preset = TreePreset::Oak;

    DEKI_TOOLTIP("Another number, another tree of the same kind: where its branches go, how it leans.")
    DEKI_EXPORT
    int32_t seed = 11;

    DEKI_TOOLTIP("The share of its leaf cards the tree keeps. Fewer are each drawn larger, so it stays full: "
                 "lower this on a small board.")
    DEKI_SLIDER(0.05, 1.0)
    DEKI_EXPORT
    float detail = 1.0f;

    DEKI_GROUP("Tree")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("The crown's outline: how long a branch is by how high on the trunk it grows. Conical is a "
                 "fir's, Hemispherical an oak's, Tend Flame a poplar's.")
    DEKI_EXPORT
    CrownShape shape = CrownShape::Hemispherical;

    DEKI_GROUP("Tree")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How tall the trunk grows, in the object's own units.")
    DEKI_EXPORT
    float size = 12.0f;

    DEKI_GROUP("Tree")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("The share of the trunk, from the ground, that carries no branches.")
    DEKI_SLIDER(0.0, 0.9)
    DEKI_EXPORT
    float bareTrunk = 0.3f;

    DEKI_GROUP("Tree")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("The trunk's radius over its length.")
    DEKI_SLIDER(0.005, 0.1)
    DEKI_EXPORT
    float thickness = 0.03f;

    DEKI_GROUP("Tree")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How much the trunk widens where it meets the ground.")
    DEKI_SLIDER(0.0, 3.0)
    DEKI_EXPORT
    float flare = 1.2f;

    DEKI_GROUP("Tree")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How many times the trunk forks at the top of its bare part.")
    DEKI_RANGE(0, 4)
    DEKI_EXPORT
    int32_t baseForks = 1;

    DEKI_GROUP("Tree")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("Branches carry twigs, and the twigs the leaves. Off, the branches carry the leaves "
                 "themselves: a fir's boughs.")
    DEKI_EXPORT
    bool twigs = true;

    DEKI_GROUP("Tree")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How hard twigs turn upward as they grow. Negative: they hang, as a willow's.")
    DEKI_SLIDER(-3.0, 3.0)
    DEKI_EXPORT
    float turnUp = 0.6f;

    DEKI_GROUP("Trunk")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How long the trunk is, of the tree's size.")
    DEKI_SLIDER(0.1, 2.0)
    DEKI_EXPORT
    float trunkLength = 0.85f;

    DEKI_GROUP("Trunk")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far the trunk wanders from straight, in degrees over its length.")
    DEKI_EXPORT
    float trunkWander = 55.0f;

    DEKI_GROUP("Trunk")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How often the trunk forks again above its first fork: forks to a segment.")
    DEKI_SLIDER(0.0, 1.0)
    DEKI_EXPORT
    float trunkForks = 0.25f;

    DEKI_GROUP("Trunk")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far a fork leans away, in degrees.")
    DEKI_EXPORT
    float trunkForkAngle = 28.0f;

    DEKI_GROUP("Trunk")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How many pieces the trunk is made of: more bend more smoothly.")
    DEKI_RANGE(1, 12)
    DEKI_EXPORT
    int32_t trunkSegments = 6;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How many branches the trunk carries.")
    DEKI_RANGE(0, 120)
    DEKI_EXPORT
    int32_t branchCount = 15;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How long a branch is where the crown is widest, of the trunk's length.")
    DEKI_SLIDER(0.05, 2.0)
    DEKI_EXPORT
    float branchLength = 0.62f;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far a branch leans from the trunk, in degrees: 90 is level.")
    DEKI_EXPORT
    float branchAngle = 52.0f;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("Negative: branches lean out more low on the trunk and less high on it, by this much. "
                 "Positive: each varies by this much.")
    DEKI_EXPORT
    float branchAngleChange = -24.0f;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far round the trunk each branch is from the one before, in degrees. Negative: "
                 "alternately to one side and the other.")
    DEKI_EXPORT
    float branchRound = 100.0f;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far a branch bends over its length, in degrees. Negative bends it down.")
    DEKI_EXPORT
    float branchBend = 34.0f;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("When not 0, a branch bends by Bend over its first half and by this over its second: an S.")
    DEKI_EXPORT
    float branchBendBack = -52.0f;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far a branch wanders, in degrees over its length.")
    DEKI_EXPORT
    float branchWander = 70.0f;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How often a branch forks: forks to a segment.")
    DEKI_SLIDER(0.0, 1.0)
    DEKI_EXPORT
    float branchForks = 0.12f;

    DEKI_GROUP("Branches")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How many pieces a branch is made of.")
    DEKI_RANGE(1, 12)
    DEKI_EXPORT
    int32_t branchSegments = 4;

    DEKI_GROUP("Twigs")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How many twigs a branch carries, at most.")
    DEKI_RANGE(0, 120)
    DEKI_EXPORT
    int32_t twigCount = 6;

    DEKI_GROUP("Twigs")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How long a twig is, of what is left of its branch beyond it.")
    DEKI_SLIDER(0.05, 2.0)
    DEKI_EXPORT
    float twigLength = 0.4f;

    DEKI_GROUP("Twigs")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far a twig leans from its branch, in degrees.")
    DEKI_EXPORT
    float twigAngle = 48.0f;

    DEKI_GROUP("Twigs")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far round the branch each twig is from the one before, in degrees.")
    DEKI_EXPORT
    float twigRound = 140.0f;

    DEKI_GROUP("Twigs")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far a twig wanders, in degrees over its length.")
    DEKI_EXPORT
    float twigWander = 40.0f;

    DEKI_GROUP("Leaves")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("Clusters are a broadleaf tree's: cards of leaves turned every way. Fronds are a conifer's: "
                 "two cards along each bough, hanging from it like a roof.")
    DEKI_EXPORT
    LeafLay leafLay = LeafLay::Clusters;

    DEKI_GROUP("Leaves")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How many clusters of leaves a twig carries.")
    DEKI_RANGE(0, 12)
    DEKI_EXPORT
    int32_t leaves = 4;

    DEKI_GROUP("Leaves")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How wide a cluster of leaves is.")
    DEKI_EXPORT
    float leafSize = 2.3f;

    DEKI_GROUP("Leaves")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How many solid masses of leaves a broadleaf crown is made of, with leaf cards round their "
                 "edges. They give the crown its volume for little drawing; 0 makes the crown of cards alone.")
    DEKI_RANGE(0, 16)
    DEKI_EXPORT
    int32_t masses = 8;

    DEKI_GROUP("Leaves")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("How far out the solid hull inside the crown reaches, of its leaves. The hull fills the crown "
                 "and hides the wood in it; 0 grows a tree with none.")
    DEKI_RANGE(0.0, 1.0)
    DEKI_EXPORT
    float hull = 0.62f;

    DEKI_GROUP("Leaves")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("The leaves inside the crown and underneath it.")
    DEKI_EXPORT
    Deki::Color leafDark = Deki::Color(42, 78, 44);

    DEKI_GROUP("Leaves")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("The leaves on top of the crown.")
    DEKI_EXPORT
    Deki::Color leafLight = Deki::Color(132, 178, 62);

    DEKI_GROUP("Leaves")
    DEKI_VISIBLE_WHEN(preset, Custom)
    DEKI_TOOLTIP("The bark.")
    DEKI_EXPORT
    Deki::Color bark = Deki::Color(92, 74, 58);

    /// The numbers the tree is grown from now: the preset's, or the
    /// component's own for Custom, with its seed and detail either way.
    TreeSpec Spec() const;

    const Deki3D::Mesh3D* ProvideMesh() override;
    /// The tree as it draws at a size: the smaller it is on the screen, the
    /// more of its leaves give way to the fewer, larger far ones, and small
    /// enough it leaves its twigs out.
    const Deki3D::Mesh3D* ProvideMeshAt(float pixelsAcross) override;
    const Deki3D::Material3D* ProvideMaterials(uint16_t& outCount) override;

private:
    /// Grows the tree again when a number changed since it was last grown.
    void Refresh();

    TreeSpec m_GrownSpec;
    bool m_Grown = false;
    TreeMesh m_Tree;
    Deki3D::Mesh3D m_Mesh;
    Deki3D::Submesh3D m_Submeshes[3];
    Deki3D::Material3D m_Materials[2];
};

}  // namespace DekiTrees
