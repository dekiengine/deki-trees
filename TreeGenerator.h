#pragma once

// Grows a tree as Weber and Penn's model does ("Creation and Rendering of
// Realistic Trees", SIGGRAPH 1995).
//
// A tree is stems at levels: the trunk (level 0), its branches (level 1),
// their twigs (level 2). Every level has the same few numbers: how many
// stems the level below carries, at what angle they leave it and how they
// go round it, how long they are, how they curve, taper and split. A stem's
// length follows the crown's shape, its thickness its length, and the top
// level carries the leaves. The numbers below have the paper's names and
// meanings, so a tree in the paper, or in the tools that follow it (Arbaro,
// Blender's Sapling), can be typed in here.
//
// Leaves are not single leaves: a tree is seen from metres away, on small
// screens, and a leaf apiece is hundreds of thousands of triangles. The
// crown is built the way games build soft foliage. A broadleaf tree's is a
// few solid masses of leaves, found from where its branches put their
// leaves, with cards of leaves only round their edges, where they make the
// outline; a conifer's is a solid hull inside and fronds over it. Masses,
// hull and cards are lit as the crown they are part of, not as flat faces:
// each corner takes its normal from where it is in the crown, which is what
// makes foliage read as soft volume and not as a pile of paper.
//
// The mesh comes out as deki-3d draws it: one vertex buffer, one index
// buffer, in parts. Colour is in the vertices.

#include "DekiTreesAPI.h"

#include "deki-3d/Mesh3D.h"

#include <deki/providers/Buffer.h>

#include <cstdint>

namespace DekiTrees
{

/// The crown's outline: how long a branch is by how high on the trunk it
/// grows (the paper's Shape, 0 to 7).
enum class CrownShape : uint8_t
{
    Conical = 0,
    Spherical = 1,
    Hemispherical = 2,
    Cylindrical = 3,
    TaperedCylindrical = 4,
    Flame = 5,
    InverseConical = 6,
    TendFlame = 7,
};

/// How a twig's leaves are laid.
enum class LeafLay : uint8_t
{
    Clusters = 0,  // a broadleaf tree's: cards facing out of the crown
    Fronds = 1,    // a conifer's: two cards along the bough, hanging from it like a roof
};

/// How a tree is grown. Branching follows Weber and Penn's model, branch by
/// branch. The others are the stylised trees games use where a tree must be
/// cheap: a trunk, a few limbs and a crown of a few solid blobs, with leaf
/// cards only round its outline (300 to 600 triangles).
enum class TreeForm : uint8_t
{
    Branching = 0,
    Round = 1,     // a broadleaf: blobs round a crown wider than tall
    Columnar = 2,  // a poplar: blobs stacked up a tall narrow crown
    Tiered = 3,    // a pine: cones in tiers up a straight trunk
};

/// A ready-made tree. Custom grows the tree from the component's own numbers.
enum class TreePreset : uint8_t
{
    Custom = 0,
    Oak = 1,
    Aspen = 2,
    Tupelo = 3,
    Fir = 4,
    Broadleaf = 5,  // stylised: a round, spreading broadleaf
    Birch = 6,      // stylised: slender and pale, a light airy crown
    Poplar = 7,     // stylised: tall and narrow
    Pine = 8,       // stylised: tiers of dark cones
    Maple = 9,      // stylised: round, in autumn colours
};

struct TreeColor
{
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    bool operator==(const TreeColor&) const = default;
};

/// The numbers of one level of stems, with the paper's names. Angles are in
/// degrees. A name ending in V is how much the number before it varies, tree
/// to tree and stem to stem.
struct StemLevel
{
    // How far a stem leans from the stem it grows on. A negative downAngleV
    // makes it lean more low on its parent and less high on it.
    float downAngle = 0.0f;
    float downAngleV = 0.0f;
    // How far round the parent each stem is from the one before. Negative:
    // the stems go alternately to one side and the other.
    float rotate = 0.0f;
    float rotateV = 0.0f;
    int32_t branches = 0;  // how many stems of this level a stem of the level below carries, at most
    // The trunk's: of the tree's scale. A branch's: of the trunk's length,
    // where the crown is widest. A twig's: of what is left of its parent
    // beyond it.
    float length = 1.0f;
    float lengthV = 0.0f;
    float taper = 1.0f;      // 0 a cylinder, 1 a cone to a point
    float segSplits = 0.0f;  // how many times a stem forks at each segment, on average
    float splitAngle = 0.0f;
    float splitAngleV = 0.0f;
    int32_t curveRes = 3;    // segments a stem is made of
    float curve = 0.0f;      // how far it bends over its length
    float curveBack = 0.0f;  // when not 0: it bends `curve` over its first half and this over its second
    float curveV = 0.0f;     // how far it wanders

    bool operator==(const StemLevel&) const = default;
};

/// The numbers a tree is grown from. Lengths are in the object's own units:
/// the paper's are metres.
struct TreeSpec
{
    int32_t seed = 1;

    CrownShape shape = CrownShape::Hemispherical;
    float baseSize = 0.2f;  // the share of the trunk, from the ground, that is bare
    float scale = 12.0f;    // the tree's size: the trunk is `level[0].length` of it
    float scaleV = 0.0f;
    int32_t levels = 3;         // of stems: 2 is a trunk and branches, 3 adds twigs
    float ratio = 0.018f;       // the trunk's radius over its length
    float ratioPower = 1.3f;    // how fast stems thin with their length
    float flare = 0.8f;         // how much the trunk widens at the ground
    int32_t baseSplits = 0;     // forks of the trunk at the top of its bare part
    float attractionUp = 0.0f;  // how hard twigs turn upward (negative: they hang)
    StemLevel level[3];

    LeafLay leafLay = LeafLay::Clusters;
    int32_t leaves = 3;     // clusters to a stem of the top level
    float leafSize = 1.1f;  // a cluster's width
    float detail = 1.0f;    // the share of the leaf cards kept; the rest grow to cover
    float hull = 0.62f;     // how far out the solid hull inside the crown reaches, of its leaves; 0: none
    int32_t masses = 0;  // solid masses of leaves a broadleaf crown is made of, cards round their edges; 0: cards only
    TreeForm form = TreeForm::Branching;
    int32_t blobs = 5;  // a stylised tree's blobs, or a tiered tree's tiers

    TreeColor leafDark{ 42, 78, 44 };
    TreeColor leafLight{ 132, 178, 62 };
    TreeColor bark{ 92, 74, 58 };

    bool operator==(const TreeSpec&) const = default;
};

/// The indices of one leaf card: two triangles.
constexpr uint32_t kLeafCardIndices = 6;

/// A grown tree. Owns its buffers.
struct TreeMesh
{
    Deki::Buffer<Deki3D::VertexPNTC> vertices;
    Deki::Buffer<uint16_t> indices;

    // The parts, as runs of the index buffer in this order.
    //
    // The solid part, called the wood: first the crown's hull and masses of
    // leaves (`hullIndices` of it, the colour of leaves), then the trunk and
    // the branches (up to `limbIndices`), then the twigs, which a tree small
    // on the screen can leave out.
    //
    // The leaves, and after them the far leaves: a second, smaller set of
    // larger cards over the same crown, for a tree small on the screen.
    // Drawn in place of the leaves they cover it as well with a third of
    // the cards. Both sets are cards of kLeafCardIndices indices each, in no
    // order of place, so any first share of a set is spread over the whole
    // crown: the first `s` of the leaves with the first `1 - s` of the far
    // leaves is a tree anywhere between the two, with nothing to see change.
    uint32_t woodIndices = 0;
    uint32_t hullIndices = 0;
    uint32_t limbIndices = 0;
    uint32_t leafIndices = 0;
    uint32_t farLeafIndices = 0;

    Deki::Vector3 boundsMin;
    Deki::Vector3 boundsMax;

    uint32_t VertexCount() const { return static_cast<uint32_t>(vertices.Count()); }
    uint32_t IndexCount() const { return static_cast<uint32_t>(indices.Count()); }
};

/// The numbers of a ready-made tree. Custom gives the defaults.
DEKI_TREES_API TreeSpec PresetSpec(TreePreset preset);

/// Grows `spec` into `outMesh`. Numbers out of range are brought into it.
/// Returns false, with a log line, when there is no memory for the mesh or
/// the tree has more corners than a mesh holds.
DEKI_TREES_API bool GrowTree(const TreeSpec& spec, TreeMesh& outMesh);

/// The side of the leaf texture, in pixels.
constexpr int kLeafTextureSize = 128;

/// Paints a cluster of leaves, kLeafTextureSize square, a byte a pixel: 255
/// where a leaf is and 0 between the leaves. The vertices give the colour.
DEKI_TREES_API bool PaintLeafTexture(Deki::Buffer<uint8_t>& outPixels);

}  // namespace DekiTrees
