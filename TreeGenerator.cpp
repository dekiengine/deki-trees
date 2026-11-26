#include "TreeGenerator.h"

#include <deki/LogSystem.h>
#include <deki/providers/Memory.h>

#include <algorithm>
#include <cmath>

namespace DekiTrees
{

namespace
{

using Deki::Vector3;
using Deki3D::VertexPNTC;

constexpr float kPi = 3.14159265f;
constexpr float kTwoPi = 6.2831853f;
constexpr float kDegrees = kPi / 180.0f;

// What a tree may be made of at most, whatever its numbers ask for.
constexpr int kMaxLevels = 3;
constexpr int kMaxBranches = 120;
constexpr int kMaxCurveRes = 12;
constexpr int kMaxLeaves = 12;
constexpr int kMaxStems = 3000;

// The far leaves, which stand in for the others on a tree small on the
// screen: this share of their number, each this much larger. The crown's
// masses are behind them, so they cover half the screen the leaves do.
constexpr float kFarLeafShare = 0.22f;
constexpr float kFarLeafSize = 1.45f;

// The crown's hull is measured in this many slices of the crown's height and
// sectors round its upright, and is this dark beside the leaves over it.
constexpr int kHullRings = 6;
constexpr int kHullSides = 8;
constexpr float kHullShade = 0.74f;

// A crown of leaf masses: at most this many, each drawn as this many slices
// and sectors; a leaf card is kept where it is at least kEdgeFrom of the
// way out of its mass, and set on the mass's surface.
constexpr int kMaxMasses = 16;
constexpr int kMassRings = 6;
constexpr int kMassSides = 10;
constexpr float kEdgeFrom = 0.5f;
constexpr float kMassBelow = 0.7f;  // a mass is this flat underneath

float Smooth(float from, float to, float x)
{
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/// A number from 0 up to 1 for three whole numbers, the same every time.
float Roll(int a, int b, int c)
{
    uint32_t h = static_cast<uint32_t>(a) * 374761393u + static_cast<uint32_t>(b) * 668265263u +
                 static_cast<uint32_t>(c) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFF) / 16777216.0f;
}

/// The tree's own run of chance: the same numbers in the same order for the
/// same seed, so growing a tree twice grows it the same.
class Chance
{
public:
    explicit Chance(int32_t seed)
        : m_State(static_cast<uint32_t>(seed) * 2654435761u + 0x9E3779B9u)
    {
    }

    /// From 0 up to 1.
    float Next()
    {
        m_State = m_State * 1664525u + 1013904223u;
        return static_cast<float>((m_State >> 8) & 0xFFFFFF) / 16777216.0f;
    }

    /// From -amount to amount.
    float Vary(float amount) { return (Next() * 2.0f - 1.0f) * amount; }

private:
    uint32_t m_State;
};

/// 0xAABBGGRR, as a vertex keeps its colour: `color` at `shade` of its brightness.
uint32_t Shaded(const TreeColor& color, float shade)
{
    const auto channel = [shade](uint8_t value)
    { return static_cast<uint32_t>(std::clamp(static_cast<float>(value) * shade, 0.0f, 255.0f)); };
    return 0xFF000000u | (channel(color.b) << 16) | (channel(color.g) << 8) | channel(color.r);
}

TreeColor Mix(const TreeColor& a, const TreeColor& b, float t)
{
    const auto channel = [t](uint8_t from, uint8_t to)
    {
        return static_cast<uint8_t>(static_cast<float>(from) + (static_cast<float>(to) - static_cast<float>(from)) * t);
    };
    return TreeColor{ channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b) };
}

/// `v` turned about `axis` (unit) by `radians`.
Vector3 Turned(const Vector3& v, const Vector3& axis, float radians)
{
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return v * c + axis.Cross(v) * s + axis * (axis.Dot(v) * (1.0f - c));
}

/// Where a stem is and how it lies: `z` runs along it, `x` and `y` across.
struct Frame
{
    Vector3 origin;
    Vector3 x = Vector3(1.0f, 0.0f, 0.0f);
    Vector3 y = Vector3(0.0f, 0.0f, -1.0f);
    Vector3 z = Vector3(0.0f, 1.0f, 0.0f);

    void TurnAboutX(float radians)
    {
        y = Turned(y, x, radians);
        z = Turned(z, x, radians);
    }
    void TurnAboutZ(float radians)
    {
        x = Turned(x, z, radians);
        y = Turned(y, z, radians);
    }
    void TurnAbout(const Vector3& axis, float radians)
    {
        x = Turned(x, axis, radians);
        y = Turned(y, axis, radians);
        z = Turned(z, axis, radians);
    }
};

/// The paper's ShapeRatio: how long a branch is, of the longest, `ratio` of
/// the way from the crown's top (0) to its foot (1).
float ShapeRatio(CrownShape shape, float ratio)
{
    ratio = std::clamp(ratio, 0.0f, 1.0f);
    switch (shape)
    {
        case CrownShape::Conical: return 0.2f + 0.8f * ratio;
        case CrownShape::Spherical: return 0.2f + 0.8f * std::sin(kPi * ratio);
        case CrownShape::Hemispherical: return 0.2f + 0.8f * std::sin(0.5f * kPi * ratio);
        case CrownShape::Cylindrical: return 1.0f;
        case CrownShape::TaperedCylindrical: return 0.5f + 0.5f * ratio;
        case CrownShape::Flame: return ratio <= 0.7f ? ratio / 0.7f : (1.0f - ratio) / 0.3f;
        case CrownShape::InverseConical: return 1.0f - 0.8f * ratio;
        case CrownShape::TendFlame:
            return ratio <= 0.7f ? 0.5f + 0.5f * ratio / 0.7f : 0.5f + 0.5f * (1.0f - ratio) / 0.3f;
    }
    return 1.0f;
}

/// Takes the tree's corners and triangles. With no buffers it only counts
/// them, which is how GrowTree learns what to allocate before a second
/// growing fills it.
class Builder
{
public:
    Builder() = default;
    Builder(VertexPNTC* vertices, uint16_t* indices)
        : m_Vertices(vertices),
          m_Indices(indices)
    {
    }

    uint16_t Corner(const Vector3& position, const Vector3& normal, float u, float v, uint32_t color)
    {
        if (m_Vertices)
        {
            VertexPNTC& vertex = m_Vertices[m_VertexCount];
            vertex.position = position;
            vertex.normal = normal;
            vertex.u = u;
            vertex.v = v;
            vertex.color = color;
        }
        m_Min = Vector3(std::min(m_Min.x, position.x), std::min(m_Min.y, position.y), std::min(m_Min.z, position.z));
        m_Max = Vector3(std::max(m_Max.x, position.x), std::max(m_Max.y, position.y), std::max(m_Max.z, position.z));
        return static_cast<uint16_t>(m_VertexCount++);
    }

    void Triangle(uint16_t a, uint16_t b, uint16_t c)
    {
        if (m_Indices)
        {
            m_Indices[m_IndexCount] = a;
            m_Indices[m_IndexCount + 1] = b;
            m_Indices[m_IndexCount + 2] = c;
        }
        m_IndexCount += 3;
    }

    uint32_t VertexCount() const { return m_VertexCount; }
    uint32_t IndexCount() const { return m_IndexCount; }
    const Vector3& Min() const { return m_Min; }
    const Vector3& Max() const { return m_Max; }

private:
    VertexPNTC* m_Vertices = nullptr;
    uint16_t* m_Indices = nullptr;
    uint32_t m_VertexCount = 0;
    uint32_t m_IndexCount = 0;
    Vector3 m_Min = Vector3(1e9f, 1e9f, 1e9f);
    Vector3 m_Max = Vector3(-1e9f, -1e9f, -1e9f);
};

/// One mass of leaves: a lumpy ellipsoid about `middle`, `reach` along each
/// axis (less underneath).
struct Mass
{
    Vector3 middle;
    Vector3 reach;
};

/// Where a place is among the masses: in which, how far out of its middle
/// (1 on its surface), and the mass's normal there.
struct MassPlace
{
    int mass = -1;
    float distance = 1e9f;
    Vector3 normal;
};

/// The crown: the box round the tree's leaves, how far the leaves reach from
/// its upright in each slice of its height and each sector round it, and the
/// masses of leaves it is made of. A leaf card takes its normal and its
/// colour from where it is in the box; the hull is drawn from the reaches.
struct Crown
{
    Vector3 low = Vector3(1e9f, 1e9f, 1e9f);
    Vector3 high = Vector3(-1e9f, -1e9f, -1e9f);
    float reach[kHullRings][kHullSides] = {};
    Mass masses[kMaxMasses];
    int massCount = 0;

    MassPlace MassAt(const Vector3& place) const
    {
        MassPlace found;
        for (int i = 0; i < massCount; ++i)
        {
            const Mass& mass = masses[i];
            const Vector3 from = place - mass.middle;
            const float reachY = from.y < 0.0f ? mass.reach.y * kMassBelow : mass.reach.y;
            const Vector3 unit(from.x / mass.reach.x, from.y / reachY, from.z / mass.reach.z);
            const float distance = unit.Length();
            if (distance < found.distance)
            {
                found.mass = i;
                found.distance = distance;
                const Vector3 slope(unit.x / mass.reach.x, unit.y / reachY, unit.z / mass.reach.z);
                found.normal = slope.LengthSquared() > 1e-8f ? slope.Normalized() : Vector3(0.0f, 1.0f, 0.0f);
            }
        }
        return found;
    }

    bool Known() const { return high.y > low.y; }
    void Take(const Vector3& place)
    {
        low = Vector3(std::min(low.x, place.x), std::min(low.y, place.y), std::min(low.z, place.z));
        high = Vector3(std::max(high.x, place.x), std::max(high.y, place.y), std::max(high.z, place.z));
    }
    /// Notes a leaf at `place` in the reaches, measured in `box`: the crown
    /// as an earlier growing found it.
    void Reach(const Vector3& place, const Crown& box)
    {
        const Vector3 middle = box.Middle();
        const float height = std::max(box.high.y - box.low.y, 0.01f);
        const int ring = std::clamp(static_cast<int>((place.y - box.low.y) / height * kHullRings), 0, kHullRings - 1);
        const float x = place.x - middle.x;
        const float z = place.z - middle.z;
        // Round the upright the way a stem's ring goes: from x towards -z.
        const float angle = std::atan2(-z, x) + kPi;
        const int side = std::clamp(static_cast<int>(angle / kTwoPi * kHullSides), 0, kHullSides - 1);
        reach[ring][side] = std::max(reach[ring][side], std::sqrt(x * x + z * z));
    }
    /// Makes the reaches fit to draw a hull from: a sector with no leaf takes
    /// its slice's reach, a slice with none its neighbour's, and each sector
    /// leans to the two beside it, so one long twig is not a spike.
    void Settle()
    {
        float mean[kHullRings];
        for (int ring = 0; ring < kHullRings; ++ring)
        {
            float sum = 0.0f;
            int found = 0;
            for (const float value : reach[ring])
            {
                sum += value;
                found += value > 0.0f ? 1 : 0;
            }
            mean[ring] = found > 0 ? sum / static_cast<float>(found) : 0.0f;
        }
        for (int ring = 0; ring < kHullRings; ++ring)
        {
            // An empty slice: half the nearest slice that has leaves.
            for (int away = 1; mean[ring] == 0.0f && away < kHullRings; ++away)
            {
                const float below = ring - away >= 0 ? mean[ring - away] : 0.0f;
                const float above = ring + away < kHullRings ? mean[ring + away] : 0.0f;
                mean[ring] = std::max(below, above) * 0.5f;
            }
            float filled[kHullSides];
            for (int side = 0; side < kHullSides; ++side)
            {
                filled[side] = reach[ring][side] > 0.0f ? reach[ring][side] : mean[ring] * 0.7f;
            }
            for (int side = 0; side < kHullSides; ++side)
            {
                reach[ring][side] = 0.5f * filled[side] + 0.25f * filled[(side + 1) % kHullSides] +
                                    0.25f * filled[(side + kHullSides - 1) % kHullSides];
            }
        }
    }
    Vector3 Middle() const { return (low + high) * 0.5f; }
    /// `place` from the crown's middle, 1 at its box's faces.
    Vector3 Within(const Vector3& place) const
    {
        const Vector3 half = (high - low) * 0.5f;
        const Vector3 from = place - Middle();
        return Vector3(from.x / std::max(half.x, 0.01f), from.y / std::max(half.y, 0.01f),
                       from.z / std::max(half.z, 0.01f));
    }
};

/// How a leaf at one place in the crown looks: lit by `normal`, `color` at
/// `shade` of its brightness.
struct LeafLook
{
    Vector3 normal;
    TreeColor color;
    float shade = 1.0f;
};

/// Out and up in the crown is bright, in and under is dark, and the normal
/// is the crown's own there, not a card's.
LeafLook LookAt(const TreeSpec& spec, const Crown& crown, const Vector3& place)
{
    const Vector3 within = crown.Known() ? crown.Within(place) : Vector3(0.0f, 0.5f, 0.0f);
    const float outward = std::min(within.Length(), 1.2f);
    LeafLook look;
    look.normal = Vector3(within.x, within.y * 0.8f + 0.35f, within.z);
    look.normal = look.normal.LengthSquared() > 1e-6f ? look.normal.Normalized() : Vector3(0.0f, 1.0f, 0.0f);
    const float height = within.y * 0.5f + 0.5f;
    const float rise = spec.leafLay == LeafLay::Fronds ? 0.25f : 0.55f;
    const float light = std::clamp(0.1f + rise * height + 0.3f * Smooth(0.4f, 1.0f, outward), 0.0f, 1.0f);
    look.color = Mix(spec.leafDark, spec.leafLight, light);
    look.shade = (0.55f + 0.45f * Smooth(0.25f, 0.95f, outward)) * (0.8f + 0.2f * (look.normal.y * 0.5f + 0.5f));
    return look;
}

/// How the surface of a mass, or a card on it, looks at `place`. All of it
/// is lit by the crown's one normal, so the crown shades as one round thing
/// and no mass is a ball of its own: light and dark go across the whole
/// crown in one smooth sweep. A mass is only a little darker where it faces
/// into the crown or down, as leaves are there.
LeafLook MassLook(const TreeSpec& spec, const Crown& crown, const Vector3& place, const Vector3& massNormal)
{
    LeafLook look = LookAt(spec, crown, place);
    const Vector3 within = crown.Known() ? crown.Within(place) : Vector3(0.0f, 0.5f, 0.0f);
    const float outward = std::min(within.Length(), 1.2f);
    Vector3 away = place - crown.Middle();
    away = away.LengthSquared() > 1e-6f ? away.Normalized() : Vector3(0.0f, 1.0f, 0.0f);
    look.shade = (0.8f + 0.2f * Smooth(0.2f, 1.0f, outward)) * (0.88f + 0.12f * (look.normal.y * 0.5f + 0.5f)) *
                 (0.9f + 0.1f * Smooth(-0.5f, 0.6f, massNormal.Dot(away)));
    return look;
}

/// The masses of leaves into `crown`: `count` groups of the leaf places, as
/// k-means finds them, each as large as its leaves are spread.
void FindMasses(Crown& crown, const Vector3* places, int placeCount, int count, float leafSize)
{
    crown.massCount = 0;
    count = std::min(count, kMaxMasses);
    if (count <= 0 || placeCount < count * 3)
    {
        return;
    }
    // Seeds as far apart as can be, from the highest leaf.
    Vector3 middles[kMaxMasses];
    int top = 0;
    for (int i = 1; i < placeCount; ++i)
    {
        top = places[i].y > places[top].y ? i : top;
    }
    middles[0] = places[top];
    for (int k = 1; k < count; ++k)
    {
        int farthest = 0;
        float farthestAway = -1.0f;
        for (int i = 0; i < placeCount; ++i)
        {
            float nearest = 1e9f;
            for (int j = 0; j < k; ++j)
            {
                nearest = std::min(nearest, (places[i] - middles[j]).LengthSquared());
            }
            if (nearest > farthestAway)
            {
                farthestAway = nearest;
                farthest = i;
            }
        }
        middles[k] = places[farthest];
    }
    const auto nearestOf = [&](const Vector3& place)
    {
        int best = 0;
        for (int j = 1; j < count; ++j)
        {
            best = (place - middles[j]).LengthSquared() < (place - middles[best]).LengthSquared() ? j : best;
        }
        return best;
    };
    int members[kMaxMasses] = {};
    for (int pass = 0; pass < 10; ++pass)
    {
        Vector3 sums[kMaxMasses];
        for (int k = 0; k < count; ++k)
        {
            sums[k] = Vector3(0.0f, 0.0f, 0.0f);
            members[k] = 0;
        }
        for (int i = 0; i < placeCount; ++i)
        {
            const int k = nearestOf(places[i]);
            sums[k] = sums[k] + places[i];
            ++members[k];
        }
        for (int k = 0; k < count; ++k)
        {
            if (members[k] > 0)
            {
                middles[k] = sums[k] * (1.0f / static_cast<float>(members[k]));
            }
        }
    }
    // Each as large as its leaves are spread, and no flatter than half a cluster.
    Vector3 spread[kMaxMasses];
    for (int k = 0; k < count; ++k)
    {
        spread[k] = Vector3(0.0f, 0.0f, 0.0f);
    }
    for (int i = 0; i < placeCount; ++i)
    {
        const int k = nearestOf(places[i]);
        const Vector3 from = places[i] - middles[k];
        spread[k] = spread[k] + Vector3(from.x * from.x, from.y * from.y, from.z * from.z);
    }
    for (int k = 0; k < count; ++k)
    {
        if (members[k] < 3)
        {
            continue;
        }
        const float share = 1.0f / static_cast<float>(members[k]);
        const auto across = [&](float sum) { return std::max(1.05f * std::sqrt(sum * share), leafSize * 0.45f); };
        Mass& mass = crown.masses[crown.massCount++];
        mass.middle = middles[k];
        mass.reach = Vector3(across(spread[k].x), across(spread[k].y), across(spread[k].z));
    }
}

/// The crown's masses of leaves into `builder`: lumpy ellipsoids, flatter
/// underneath, each a little its own way.
void GrowMasses(const TreeSpec& spec, const Crown& crown, Builder& builder)
{
    for (int i = 0; i < crown.massCount; ++i)
    {
        const Mass& mass = crown.masses[i];
        const float twist = Roll(i, spec.seed, 1301) * kTwoPi;
        const float lumps = 2.0f + std::floor(Roll(i, spec.seed, 1302) * 3.0f);
        uint16_t first = 0;
        for (int ring = 0; ring <= kMassRings; ++ring)
        {
            const float latitude = kPi * (static_cast<float>(ring) / kMassRings - 0.5f);  // from the foot up
            for (int side = 0; side <= kMassSides; ++side)
            {
                const float longitude = kTwoPi * static_cast<float>(side % kMassSides) / kMassSides;
                Vector3 unit(std::cos(latitude) * std::cos(longitude), std::sin(latitude),
                             std::cos(latitude) * std::sin(longitude));
                // Lumps round it, so its outline is never an ellipse.
                const float lump = 1.0f + 0.14f * std::sin(lumps * longitude + twist) * std::cos(latitude) +
                                   0.08f * std::sin(2.0f * latitude + twist * 0.7f);
                const float reachY = unit.y < 0.0f ? mass.reach.y * kMassBelow : mass.reach.y;
                const Vector3 place =
                    mass.middle + Vector3(unit.x * mass.reach.x, unit.y * reachY, unit.z * mass.reach.z) * lump;
                Vector3 slope(unit.x / mass.reach.x, unit.y / reachY, unit.z / mass.reach.z);
                slope = slope.LengthSquared() > 1e-8f ? slope.Normalized() : Vector3(0.0f, 1.0f, 0.0f);
                const LeafLook look = MassLook(spec, crown, place, slope);
                const uint16_t corner =
                    builder.Corner(place, look.normal, static_cast<float>(side) / kMassSides,
                                   static_cast<float>(ring) / kMassRings, Shaded(look.color, look.shade));
                if (ring == 0 && side == 0)
                {
                    first = corner;
                }
            }
        }
        for (int ring = 0; ring < kMassRings; ++ring)
        {
            for (int side = 0; side < kMassSides; ++side)
            {
                const uint16_t a = static_cast<uint16_t>(first + ring * (kMassSides + 1) + side);
                const uint16_t c = static_cast<uint16_t>(a + kMassSides + 1);
                builder.Triangle(a, c, static_cast<uint16_t>(a + 1));
                builder.Triangle(static_cast<uint16_t>(a + 1), c, static_cast<uint16_t>(c + 1));
            }
        }
    }
}

/// The crown's hull into `builder`: a closed shape inside the leaves, drawn
/// from how far they reach in each slice and sector, the colour of leaves in
/// shade. It fills the crown where cards alone leave it thin, and hides the
/// wood inside it.
void GrowHull(const TreeSpec& spec, const Crown& crown, Builder& builder)
{
    // A crown of masses needs none: the masses fill it, and a hull inside them is drawn over.
    if (spec.hull <= 0.0f || !crown.Known() || crown.massCount > 0)
    {
        return;
    }
    const Vector3 middle = crown.Middle();
    const float height = crown.high.y - crown.low.y;
    const auto corner = [&](const Vector3& place)
    {
        const LeafLook look = LookAt(spec, crown, place);
        return builder.Corner(place, look.normal, 0.0f, 0.0f, Shaded(look.color, look.shade * kHullShade));
    };
    uint16_t rings[kHullRings + 1];
    for (int ring = 0; ring <= kHullRings; ++ring)
    {
        // From above the lowest leaves to a little under the highest, and
        // drawn in at its foot and its top, where it closes. A broadleaf
        // tree's starts higher: one walks under it and looks up into it.
        const float foot = spec.leafLay == LeafLay::Fronds ? 0.06f : 0.24f;
        const float y = crown.low.y + height * (foot + (0.9f - foot) * static_cast<float>(ring) / kHullRings);
        float closing = 1.0f;
        if (ring == 0)
        {
            closing = 0.4f;
        }
        else if (ring == 1 || ring == kHullRings - 1)
        {
            closing = 0.85f;
        }
        else if (ring == kHullRings)
        {
            closing = 0.42f;
        }
        for (int side = 0; side <= kHullSides; ++side)
        {
            const int sector = side % kHullSides;
            const float below = crown.reach[std::max(ring - 1, 0)][sector];
            const float above = crown.reach[std::min(ring, kHullRings - 1)][sector];
            const float radius = (below + above) * 0.5f * spec.hull * closing;
            const float angle = (static_cast<float>(sector) + 0.5f) * kTwoPi / kHullSides - kPi;
            const uint16_t at =
                corner(Vector3(middle.x + std::cos(angle) * radius, y, middle.z - std::sin(angle) * radius));
            if (side == 0)
            {
                rings[ring] = at;
            }
        }
    }
    for (int ring = 0; ring < kHullRings; ++ring)
    {
        for (int side = 0; side < kHullSides; ++side)
        {
            const uint16_t a = static_cast<uint16_t>(rings[ring] + side);
            const uint16_t c = static_cast<uint16_t>(rings[ring + 1] + side);
            builder.Triangle(a, static_cast<uint16_t>(a + 1), c);
            builder.Triangle(static_cast<uint16_t>(a + 1), static_cast<uint16_t>(c + 1), c);
        }
    }
    const uint16_t foot =
        corner(Vector3(middle.x, crown.low.y + height * (spec.leafLay == LeafLay::Fronds ? 0.02f : 0.2f), middle.z));
    const uint16_t top = corner(Vector3(middle.x, crown.low.y + height * 0.95f, middle.z));
    for (int side = 0; side < kHullSides; ++side)
    {
        const uint16_t low = static_cast<uint16_t>(rings[0] + side);
        const uint16_t high = static_cast<uint16_t>(rings[kHullRings] + side);
        builder.Triangle(foot, static_cast<uint16_t>(low + 1), low);
        builder.Triangle(high, static_cast<uint16_t>(high + 1), top);
    }
}

/// What one growing of the tree puts into the builder: the model is grown
/// the same every time, and each part of the mesh is one growing that keeps
/// only its own.
enum class Part
{
    Survey,  // nothing: the growing only finds the crown
    Limbs,   // the trunk and the branches
    Twigs,   // the stems of the top level, where there are three levels
    Leaves,
    FarLeaves,
};

/// One growing of a tree into a Builder.
class Growth
{
public:
    Growth(const TreeSpec& spec, Builder& builder, Part part, const Crown& crown)
        : m_Spec(spec),
          m_Builder(builder),
          m_Part(part),
          m_Crown(crown),
          m_Chance(spec.seed)
    {
    }

    void Grow()
    {
        const StemLevel& trunk = m_Spec.level[0];
        m_Scale = m_Spec.scale + m_Chance.Vary(m_Spec.scaleV);
        const float length = std::max((trunk.length + m_Chance.Vary(trunk.lengthV)) * m_Scale, 0.1f);
        const float radius = length * m_Spec.ratio;
        Stem stem;
        stem.level = 0;
        stem.length = length;
        stem.radius = radius;
        stem.bare = m_Spec.baseSize * length;
        PlanChildren(stem, length, 0.0f, 1.0f);
        Frame frame;
        frame.origin = Vector3(0.0f, -0.02f * length, 0.0f);  // its foot a little into the ground
        Segments(stem, frame, 0, 0.0f, false, 1.0f);
    }

    /// The box round the leaf cards' middles, as the growing found them.
    const Crown& Found() const { return m_Found; }
    /// How many leaf clusters the tree has, kept or not.
    int Clusters() const { return m_Cards; }
    /// A survey also writes each cluster's place into `places`, one for each
    /// of Clusters().
    void Collect(Vector3* places) { m_Places = places; }

private:
    /// A stem as the model sees it, shared by the forks it splits into.
    struct Stem
    {
        int level = 0;
        float length = 1.0f;
        float radius = 0.1f;
        float bare = 0.0f;  // from its foot, the length that carries nothing
        int children = 0;   // stems of the next level it carries
        float childSpacing = 1.0f;
        float lengthChildMax = 1.0f;
        float turned = 0.0f;     // how far round it the last child was put, radians
        float side = 1.0f;       // which side the next child goes, when they alternate
        float splitDebt = 0.0f;  // of forks owed: a fork is whole, the number asked for is not
        float childDebt = 0.0f;
        float offsetOnParent = 0.0f;
        float parentLength = 1.0f;
    };

    const StemLevel& Level(int level) const { return m_Spec.level[std::min(level, kMaxLevels - 1)]; }
    bool TopLevel(int level) const { return level >= m_Spec.levels - 1; }

    /// Whether this growing keeps the wood of a stem of `level`.
    bool KeepsWood(int level) const
    {
        const bool twig = m_Spec.levels >= 3 && TopLevel(level);
        return m_Part == (twig ? Part::Twigs : Part::Limbs);
    }

    /// A stem's radius `along` it (0 its foot, 1 its tip): the paper's taper.
    float RadiusAt(const Stem& stem, float along) const
    {
        const float taper = Level(stem.level).taper;
        const float unit = taper < 1.0f ? taper : (taper < 2.0f ? 2.0f - taper : 0.0f);
        const float tapered = stem.radius * (1.0f - unit * along);
        float radius = tapered;
        if (taper >= 1.0f)
        {
            // A tip rounded off, or a stem of beads.
            const float fromTip = (1.0f - along) * stem.length;
            const float depth = (taper < 2.0f || fromTip < tapered) ? 1.0f : taper - 2.0f;
            const float inBead =
                taper < 2.0f ? fromTip
                             : std::fabs(fromTip - 2.0f * tapered * std::floor(fromTip / (2.0f * tapered) + 0.5f));
            if (!(taper < 2.0f && inBead >= tapered))
            {
                const float under = tapered * tapered - (inBead - tapered) * (inBead - tapered);
                radius = (1.0f - depth) * tapered + depth * std::sqrt(std::max(under, 0.0f));
            }
        }
        if (stem.level == 0)
        {
            // The trunk widens where it meets the ground.
            const float y = std::max(1.0f - 8.0f * along, 0.0f);
            radius *= m_Spec.flare * (std::pow(100.0f, y) - 1.0f) / 100.0f + 1.0f;
        }
        return std::max(radius, stem.length * 0.0004f);
    }

    /// How many stems of the next level `stem` carries and how far apart.
    void PlanChildren(Stem& stem, float parentLength, float offsetOnParent, float lengthChildMaxOfIt)
    {
        stem.parentLength = parentLength;
        stem.offsetOnParent = offsetOnParent;
        stem.children = 0;
        if (TopLevel(stem.level))
        {
            return;
        }
        const StemLevel& next = Level(stem.level + 1);
        float count = static_cast<float>(next.branches);
        if (stem.level == 1)
        {
            // Fewer on a short branch.
            count *= 0.2f + 0.8f * (stem.length / parentLength) / std::max(lengthChildMaxOfIt, 0.01f);
        }
        else if (stem.level > 1)
        {
            count *= 1.0f - 0.5f * offsetOnParent / parentLength;
        }
        stem.children = std::clamp(static_cast<int>(count + 0.5f), 0, kMaxBranches);
        stem.childSpacing = (stem.length - stem.bare) / static_cast<float>(std::max(stem.children, 1));
    }

    /// A ring of a stem's surface at `frame`. Returns its first corner.
    uint16_t Ring(const Frame& frame, float radius, int sides, uint32_t color)
    {
        uint16_t first = 0;
        for (int i = 0; i <= sides; ++i)
        {
            const float angle = static_cast<float>(i) * kTwoPi / static_cast<float>(sides);
            const Vector3 normal = frame.x * std::cos(angle) + frame.y * std::sin(angle);
            const uint16_t corner = m_Builder.Corner(frame.origin + normal * radius, normal,
                                                     static_cast<float>(i) / static_cast<float>(sides), 0.0f, color);
            if (i == 0)
            {
                first = corner;
            }
        }
        return first;
    }

    void Join(uint16_t lower, uint16_t upper, int sides)
    {
        for (int i = 0; i < sides; ++i)
        {
            const uint16_t a = static_cast<uint16_t>(lower + i);
            const uint16_t b = static_cast<uint16_t>(a + 1);
            const uint16_t c = static_cast<uint16_t>(upper + i);
            const uint16_t d = static_cast<uint16_t>(c + 1);
            m_Builder.Triangle(a, b, c);
            m_Builder.Triangle(b, d, c);
        }
    }

    uint32_t BarkAt(const Stem& stem, float along) const
    {
        // Darker at the trunk's foot and in under the crown.
        const float shade = stem.level == 0 ? 0.62f + 0.3f * Smooth(0.0f, 0.5f, along) : 0.8f - 0.08f * stem.level;
        return Shaded(m_Spec.bark, shade);
    }

    /// Grows a stem's segments from `first` on, from `frame`: its surface,
    /// the stems and leaves it carries, and its forks. `straighten` is turned
    /// back each segment, the way a fork straightens after it has leaned
    /// away; `share` is how much of the stem's children this fork carries.
    void Segments(Stem& stem, Frame frame, int first, float straighten, bool fork, float share)
    {
        const StemLevel& level = Level(stem.level);
        const int segments = std::clamp(level.curveRes, 1, kMaxCurveRes);
        const float segmentLength = stem.length / static_cast<float>(segments);
        const int sides = stem.level == 0 ? 8 : (stem.level == 1 ? 4 : 3);
        const bool wood = KeepsWood(stem.level);
        // A twig is drawn as one straight piece from its foot to its tip: it
        // is thin and half hidden, and there are many.
        const bool onePiece = stem.level >= 2 && level.segSplits == 0.0f;

        uint16_t ring = 0;
        if (wood)
        {
            const float along = static_cast<float>(first) / static_cast<float>(segments);
            ring = Ring(frame, RadiusAt(stem, along), sides, BarkAt(stem, along));
        }
        for (int s = first; s < segments; ++s)
        {
            // The bend at this segment's start.
            if (s > 0 || fork)
            {
                float bend = level.curveBack == 0.0f ? level.curve / static_cast<float>(segments)
                                                     : (s < (segments + 1) / 2 ? level.curve : level.curveBack) /
                                                           (static_cast<float>(segments) * 0.5f);
                bend += m_Chance.Vary(std::fabs(level.curveV)) / static_cast<float>(segments);
                frame.TurnAboutX(bend * kDegrees);
                if (straighten != 0.0f)
                {
                    frame.TurnAboutX(straighten);
                }
                if (stem.level >= 2 && m_Spec.attractionUp != 0.0f)
                {
                    // A twig turns upward by how far it leans and how it lies.
                    const float declination = std::acos(std::clamp(frame.z.y, -1.0f, 1.0f));
                    const float orientation = std::acos(std::clamp(frame.y.y, -1.0f, 1.0f));
                    frame.TurnAboutX(-m_Spec.attractionUp * declination * std::cos(orientation) /
                                     static_cast<float>(segments));
                }
            }

            // What it carries along this segment.
            const float from = static_cast<float>(s) * segmentLength;
            if (stem.children > 0)
            {
                for (int k = 0; k < stem.children; ++k)
                {
                    const float offset = stem.bare + (static_cast<float>(k) + 0.5f) * stem.childSpacing;
                    if (offset < from || offset >= from + segmentLength)
                    {
                        continue;
                    }
                    // A fork carries its share of the stem's children.
                    stem.childDebt += share;
                    const bool carried = stem.childDebt >= 0.999f;
                    if (carried)
                    {
                        stem.childDebt -= 1.0f;
                    }
                    Child(stem, frame, offset, offset - from, carried);
                }
            }
            if (TopLevel(stem.level))
            {
                Leaves(stem, frame, from, segmentLength);
            }

            frame.origin = frame.origin + frame.z * segmentLength;
            if (wood && (!onePiece || s + 1 == segments))
            {
                const float along = static_cast<float>(s + 1) / static_cast<float>(segments);
                const uint16_t next = Ring(frame, RadiusAt(stem, along), sides, BarkAt(stem, along));
                Join(ring, next, sides);
                ring = next;
            }

            // Forks at this segment's end.
            if (s + 1 >= segments)
            {
                continue;
            }
            int forks = 0;
            if (stem.level == 0 && s == 0 && m_Spec.baseSplits > 0)
            {
                forks = m_Spec.baseSplits;
            }
            else
            {
                const float owed = level.segSplits + stem.splitDebt;
                forks = static_cast<int>(owed + 0.5f);
                stem.splitDebt = owed - static_cast<float>(forks);
            }
            if (forks <= 0 || m_Stems >= kMaxStems)
            {
                continue;
            }
            const float left = static_cast<float>(segments - s - 1);
            const float declination = std::acos(std::clamp(frame.z.y, -1.0f, 1.0f)) / kDegrees;
            const float each = share / static_cast<float>(forks + 1);
            for (int f = 0; f <= forks; ++f)
            {
                // Each fork leans away, less the more the stem leans already,
                // and goes its own way round the tree's upright.
                const float lean =
                    std::max(level.splitAngle + m_Chance.Vary(level.splitAngleV) - declination, 0.0f) * kDegrees;
                const float chance = m_Chance.Next();
                float round = (20.0f + 0.75f * (30.0f + std::fabs(declination - 90.0f)) * chance * chance) * kDegrees;
                if (m_Chance.Next() < 0.5f)
                {
                    round = -round;
                }
                Frame away = frame;
                away.TurnAboutX(lean);
                away.TurnAbout(Vector3(0.0f, 1.0f, 0.0f), round + static_cast<float>(f) * kTwoPi / (forks + 1));
                if (f == forks)
                {
                    // The stem itself is the last of them and goes on here.
                    frame = away;
                    straighten = -lean / left;
                    share = each;
                    fork = true;
                    if (wood)
                    {
                        const float along = static_cast<float>(s + 1) / static_cast<float>(segments);
                        ring = Ring(frame, RadiusAt(stem, along), sides, BarkAt(stem, along));
                    }
                    break;
                }
                ++m_Stems;
                Segments(stem, away, s + 1, -lean / left, true, each);
            }
        }
    }

    /// A stem of the next level, `offset` along `stem` and `into` the
    /// segment `frame` starts. Not `carried`: its chance is still taken, so
    /// the tree grows the same, and nothing of it is grown.
    void Child(Stem& stem, const Frame& frame, float offset, float into, bool carried)
    {
        const StemLevel& level = Level(stem.level + 1);
        const float lengthChildMax = level.length + m_Chance.Vary(level.lengthV);
        Stem child;
        child.level = stem.level + 1;
        const float grows = std::max(stem.length - stem.bare, 0.001f);
        if (stem.level == 0)
        {
            child.length = stem.length * lengthChildMax * ShapeRatio(m_Spec.shape, (stem.length - offset) / grows);
        }
        else
        {
            child.length = lengthChildMax * (stem.length - 0.6f * offset);
        }
        child.length = std::max(child.length, stem.length * 0.02f);
        // As thick as its length says, and no thicker than the stem it leaves.
        child.radius = std::min(stem.radius * std::pow(child.length / stem.length, m_Spec.ratioPower),
                                RadiusAt(stem, offset / stem.length));

        float down = level.downAngle;
        if (level.downAngleV >= 0.0f)
        {
            down += m_Chance.Vary(level.downAngleV);
        }
        else
        {
            // More low on its parent, less high on it.
            m_Chance.Next();
            down += level.downAngleV * (1.0f - 2.0f * ShapeRatio(CrownShape::Conical, (stem.length - offset) / grows));
        }
        float round = 0.0f;
        if (level.rotate >= 0.0f)
        {
            stem.turned += (level.rotate + m_Chance.Vary(level.rotateV)) * kDegrees;
            round = stem.turned;
        }
        else
        {
            // To one side, then the other.
            stem.side = -stem.side;
            round = stem.side * (180.0f + level.rotate + m_Chance.Vary(level.rotateV)) * kDegrees;
        }
        if (!carried || m_Stems >= kMaxStems)
        {
            return;
        }
        ++m_Stems;
        Frame at = frame;
        at.origin = frame.origin + frame.z * into;
        at.TurnAboutZ(round);
        at.TurnAboutX(down * kDegrees);
        PlanChildren(child, stem.length, offset, lengthChildMax);
        Segments(child, at, 0, 0.0f, false, 1.0f);
    }

    /// A leaf card: `across` and `up` are its half width and its height from
    /// `foot`, `normal` what it is lit by.
    void Card(const Vector3& foot, const Vector3& across, const Vector3& up, const Vector3& normal, uint32_t footColor,
              uint32_t topColor)
    {
        const uint16_t a = m_Builder.Corner(foot - across, normal, 0.0f, 0.0f, footColor);
        const uint16_t b = m_Builder.Corner(foot + across, normal, 1.0f, 0.0f, footColor);
        const uint16_t c = m_Builder.Corner(foot + across + up, normal, 1.0f, 1.0f, topColor);
        const uint16_t d = m_Builder.Corner(foot - across + up, normal, 0.0f, 1.0f, topColor);
        m_Builder.Triangle(a, b, c);
        m_Builder.Triangle(a, c, d);
    }

    /// The leaves a stem of the top level carries along the segment `frame`
    /// starts, `from` along the stem.
    void Leaves(const Stem& stem, const Frame& frame, float from, float segmentLength)
    {
        const int leaves = std::clamp(m_Spec.leaves, 0, kMaxLeaves);
        const float detail = std::clamp(m_Spec.detail, 0.05f, 1.0f);
        const bool far = m_Part == Part::FarLeaves;
        const bool kept = m_Part == Part::Leaves || far;
        // Fewer cards are each larger, so the crown stays covered.
        const float grown = std::pow(detail, -0.35f) * (far ? kFarLeafSize : 1.0f);
        for (int i = 0; i < leaves; ++i)
        {
            // Along its outer part: a twig is bare where it leaves its branch.
            const float bare = m_Spec.leafLay == LeafLay::Fronds ? 0.1f : 0.25f;
            const float offset =
                stem.length * (bare + (1.0f - bare) * (static_cast<float>(i) + 0.5f) / static_cast<float>(leaves));
            if (offset < from || offset >= from + segmentLength)
            {
                continue;
            }
            const int card = m_Cards++;
            const float size = m_Spec.leafSize * (0.8f + 0.4f * m_Chance.Next());
            const float turn = m_Chance.Next() * kTwoPi;
            const float tilt = m_Chance.Vary(1.0f);
            const Vector3 anyWay(m_Chance.Vary(1.0f), m_Chance.Vary(1.0f), m_Chance.Vary(1.0f));
            const float tone = 0.94f + 0.12f * m_Chance.Next();
            const float aside = m_Chance.Vary(0.3f);
            const float above = m_Chance.Vary(0.3f);
            Vector3 place = frame.origin + frame.z * (offset - from);
            if (m_Spec.leafLay == LeafLay::Clusters)
            {
                // Off the twig a little, each its own way, so the clusters do not sit in a row.
                place = place + (frame.x * aside + frame.y * above) * size;
            }
            // Leaves hang over the ground, not in it.
            place.y = std::max(place.y, size * 0.45f);
            m_Found.Take(place);
            if (m_Part == Part::Survey && m_Crown.Known())
            {
                m_Found.Reach(place, m_Crown);
            }
            if (m_Part == Part::Survey && m_Places != nullptr)
            {
                m_Places[card] = place;
            }
            if (!kept || Roll(card, m_Spec.seed, 1211) >= detail ||
                (far && Roll(card, m_Spec.seed, 1217) >= kFarLeafShare))
            {
                continue;
            }

            // On a crown of masses a cluster deep in its mass is hidden by
            // it; the rest are set on the mass's surface, so half of each
            // stands out of it and makes the outline, and look as the mass
            // does there.
            const bool edging = m_Crown.massCount > 0 && m_Spec.leafLay == LeafLay::Clusters;
            const MassPlace onMass = edging ? m_Crown.MassAt(place) : MassPlace{};
            if (edging)
            {
                if (onMass.distance < kEdgeFrom)
                {
                    continue;
                }
                if (onMass.distance < 1.0f)
                {
                    const Vector3& middle = m_Crown.masses[onMass.mass].middle;
                    place = middle + (place - middle) * (1.0f / onMass.distance);
                }
            }

            // Its place in the crown says how it is lit and how light it is.
            // A card is a little darker at its foot: enough to tell the
            // clusters apart, not so much that the crown is scales.
            const LeafLook look =
                edging ? MassLook(m_Spec, m_Crown, place, onMass.normal) : LookAt(m_Spec, m_Crown, place);
            const Vector3 out = look.normal;
            const uint32_t footColor = Shaded(look.color, look.shade * tone * (edging ? 0.97f : 0.88f));
            const uint32_t topColor = Shaded(look.color, look.shade * tone * 1.04f);
            const float half = size * 0.5f * grown;
            if (far && m_Crown.Known())
            {
                // A far leaf is larger about a middle drawn into the crown by
                // as much, so its outer edge is where the leaf it stands for
                // has its own: the tree's outline stays as it is while its
                // leaves change.
                const float larger = half * (1.0f - 1.0f / kFarLeafSize);
                if (m_Spec.leafLay == LeafLay::Fronds)
                {
                    // A frond lies along its bough: back along it.
                    place = place - frame.z * std::min(larger * 1.3f, offset);
                }
                else
                {
                    const Vector3 inward = (edging ? m_Crown.masses[onMass.mass].middle : m_Crown.Middle()) - place;
                    const float away = inward.Length();
                    if (away > 1e-3f)
                    {
                        place = place + inward * (std::min(larger * 0.9f, away * 0.6f) / away);
                    }
                }
            }

            if (m_Spec.leafLay == LeafLay::Fronds)
            {
                // Two cards along the bough, hanging from it like a roof.
                const Vector3 along = frame.z;
                Vector3 side = along.Cross(Vector3(0.0f, 1.0f, 0.0f));
                side = side.LengthSquared() > 1e-6f ? side.Normalized() : frame.x;
                const Vector3 hang = side.Cross(along).Normalized() * -1.0f;  // down, square to the bough
                for (const float way : { -1.0f, 1.0f })
                {
                    const Vector3 slope = (side * (way * 0.82f) + hang * 0.57f) * (half * 2.0f);
                    Card(place - hang * (half * 0.15f), along * (half * 1.3f), slope, out, footColor, topColor);
                }
                continue;
            }
            // Two cards crossed, turned any way at all with a lean out of the
            // crown: from whatever side the tree is seen, one of each pair
            // faces it, where cards all facing out are edge-on at the crown's
            // outline and leave it thin.
            Vector3 facing = out * 0.5f + anyWay;
            facing = facing.LengthSquared() > 1e-4f ? facing.Normalized() : out;
            facing = Turned(facing, Vector3(0.0f, 1.0f, 0.0f), tilt);
            Vector3 across = Vector3(0.0f, 1.0f, 0.0f).Cross(facing);
            across = across.LengthSquared() > 1e-6f ? across.Normalized() : Vector3(1.0f, 0.0f, 0.0f);
            const Vector3 up = facing.Cross(across);
            // Turned in its own plane, so no two clusters sit the same way up.
            const Vector3 acrossTurned = across * std::cos(turn) + up * std::sin(turn);
            const Vector3 upTurned = up * std::cos(turn) - across * std::sin(turn);
            Card(place - upTurned * half, acrossTurned * half, upTurned * (half * 2.0f), out, footColor, topColor);
            if (!edging)
            {
                // Round the masses one card does: the mass is behind it.
                Card(place - upTurned * half, facing * half, upTurned * (half * 2.0f), out, footColor, topColor);
            }
        }
    }

    const TreeSpec& m_Spec;
    Builder& m_Builder;
    Part m_Part;
    const Crown& m_Crown;
    Crown m_Found;
    Vector3* m_Places = nullptr;
    Chance m_Chance;
    float m_Scale = 1.0f;
    int m_Stems = 0;
    int m_Cards = 0;
};

/// Each set of a mesh's leaves into no order of place, the same for the same
/// tree, so any first share of its cards is spread over the whole crown.
void Shuffle(TreeMesh& mesh, int32_t seed)
{
    uint16_t* cards = mesh.indices.Data() + mesh.woodIndices;
    for (const uint32_t run : { mesh.leafIndices, mesh.farLeafIndices })
    {
        for (uint32_t left = run / kLeafCardIndices; left > 1; --left)
        {
            const uint32_t pick = std::min(
                static_cast<uint32_t>(Roll(static_cast<int>(left), seed, 1231) * static_cast<float>(left)), left - 1);
            std::swap_ranges(cards + (left - 1) * kLeafCardIndices, cards + left * kLeafCardIndices,
                             cards + pick * kLeafCardIndices);
        }
        cards += run;
    }
}

/// `spec` with every number inside what the generator can grow.
TreeSpec Bounded(const TreeSpec& spec)
{
    TreeSpec bounded = spec;
    bounded.scale = std::clamp(spec.scale, 0.5f, 200.0f);
    bounded.scaleV = std::clamp(spec.scaleV, 0.0f, bounded.scale * 0.5f);
    bounded.baseSize = std::clamp(spec.baseSize, 0.0f, 0.9f);
    bounded.levels = std::clamp(spec.levels, 1, kMaxLevels);
    bounded.ratio = std::clamp(spec.ratio, 0.002f, 0.2f);
    bounded.ratioPower = std::clamp(spec.ratioPower, 0.5f, 4.0f);
    bounded.flare = std::clamp(spec.flare, 0.0f, 3.0f);
    bounded.baseSplits = std::clamp(spec.baseSplits, 0, 4);
    bounded.attractionUp = std::clamp(spec.attractionUp, -3.0f, 3.0f);
    for (StemLevel& level : bounded.level)
    {
        level.branches = std::clamp(level.branches, 0, kMaxBranches);
        level.length = std::clamp(level.length, 0.01f, 3.0f);
        level.lengthV = std::clamp(level.lengthV, 0.0f, level.length);
        level.taper = std::clamp(level.taper, 0.0f, 3.0f);
        level.segSplits = std::clamp(level.segSplits, 0.0f, 2.0f);
        level.curveRes = std::clamp(level.curveRes, 1, kMaxCurveRes);
    }
    bounded.leaves = std::clamp(spec.leaves, 0, kMaxLeaves);
    bounded.leafSize = std::clamp(spec.leafSize, 0.02f, bounded.scale);
    bounded.detail = std::clamp(spec.detail, 0.05f, 1.0f);
    bounded.hull = std::clamp(spec.hull, 0.0f, 1.0f);
    bounded.masses = bounded.leafLay == LeafLay::Clusters ? std::clamp(spec.masses, 0, kMaxMasses) : 0;
    bounded.blobs = std::clamp(spec.blobs, 1, 8);
    return bounded;
}

/// A stylised tree, one part of it at a time into `builder`, the same for
/// the same spec: so it can be counted, then filled.
class Stylised
{
public:
    Stylised(const TreeSpec& spec, Builder& builder, Part part)
        : m_Spec(spec),
          m_Builder(builder),
          m_Part(part),
          m_Chance(spec.seed)
    {
        Plan();
    }

    void Grow()
    {
        if (m_Part == Part::Survey || m_Part == Part::Twigs)
        {
            return;
        }
        if (m_Part == Part::Limbs)
        {
            Wood();
            return;
        }
        Leaves(m_Part == Part::FarLeaves);
    }

    /// The crown's solid blobs (or tiers): drawn first, as the hull.
    void Blobs()
    {
        if (m_Spec.form == TreeForm::Tiered)
        {
            for (int i = 0; i < m_Count; ++i)
            {
                Tier(i);
            }
            return;
        }
        for (int i = 0; i < m_Count; ++i)
        {
            Blob(i);
        }
    }

private:
    static constexpr int kMaxBlobs = 8;
    static constexpr int kRings = 4;  // a blob's rings between its poles
    static constexpr int kSides = 8;  // and corners round each
    static constexpr int kTierSides = 9;

    struct BlobPlan
    {
        Vector3 middle;
        Vector3 reach;
        float twist = 0.0f;
        float lumps = 3.0f;
    };

    /// Where everything goes. Only chance taken here, so every part sees the
    /// same tree.
    void Plan()
    {
        const float h = m_Spec.scale * (1.0f + m_Chance.Vary(m_Spec.scaleV / std::max(m_Spec.scale, 0.1f)));
        m_Height = h;
        m_Count = std::clamp(m_Spec.blobs, 1, kMaxBlobs);
        const float lean = m_Chance.Vary(1.0f) * 0.04f * h;
        const float leanAngle = m_Chance.Next() * kTwoPi;
        m_Lean = Vector3(std::cos(leanAngle) * lean, 0.0f, std::sin(leanAngle) * lean);
        m_Twist = m_Chance.Vary(0.6f);
        switch (m_Spec.form)
        {
            case TreeForm::Columnar:
            {
                m_TrunkTop = 0.3f * h;
                m_TrunkRadius = 0.028f * h;
                const float rx = 0.15f * h;
                for (int i = 0; i < m_Count; ++i)
                {
                    const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(m_Count);
                    const float width = rx * (1.05f - 0.55f * t * t) * (0.9f + 0.2f * m_Chance.Next());
                    BlobPlan& b = m_Blob[i];
                    b.middle = Vector3(m_Chance.Vary(0.25f) * rx, (0.36f + 0.54f * t) * h, m_Chance.Vary(0.25f) * rx);
                    b.reach = Vector3(width, width * 1.45f, width);
                    b.twist = m_Chance.Next() * kTwoPi;
                    b.lumps = 2.0f + std::floor(m_Chance.Next() * 3.0f);
                }
                break;
            }
            case TreeForm::Tiered:
            {
                m_TrunkTop = 0.97f * h;
                m_TrunkRadius = 0.026f * h;
                for (int i = 0; i < m_Count; ++i)
                {
                    const float t = static_cast<float>(i) / static_cast<float>(std::max(m_Count - 1, 1));
                    BlobPlan& b = m_Blob[i];
                    // A tier's rim, its radius, and its height up to the next.
                    b.middle = Vector3(0.0f, (0.2f + 0.62f * t) * h, 0.0f);
                    const float radius = (0.34f - 0.24f * t) * h * (0.92f + 0.16f * m_Chance.Next());
                    b.reach = Vector3(radius, (0.26f - 0.08f * t) * h, radius);
                    b.twist = m_Chance.Next() * kTwoPi;
                }
                break;
            }
            case TreeForm::Branching:
            case TreeForm::Round:
            default:
            {
                // A broadleaf: one blob on top and the rest round the crown, a little apart.
                const bool slender = m_Spec.ratio < 0.02f;  // a birch's trunk is slender, and its crown airy
                m_TrunkTop = (slender ? 0.48f : 0.4f) * h;
                m_TrunkRadius = (slender ? 0.022f : 0.042f) * h;
                const float rx = (slender ? 0.24f : 0.34f) * h, ry = (slender ? 0.27f : 0.26f) * h;
                const float cy = (slender ? 0.7f : 0.64f) * h;
                for (int i = 0; i < m_Count; ++i)
                {
                    BlobPlan& b = m_Blob[i];
                    float size;
                    if (i == 0)
                    {
                        b.middle = Vector3(0.0f, cy + 0.32f * ry, 0.0f);
                        size = 0.58f;
                    }
                    else
                    {
                        const float a =
                            (static_cast<float>(i) + m_Chance.Vary(0.3f)) * kTwoPi / static_cast<float>(m_Count - 1);
                        const float out = (0.55f + 0.15f * m_Chance.Next()) * rx;
                        b.middle = Vector3(std::cos(a) * out, cy + m_Chance.Vary(0.35f) * ry, -std::sin(a) * out);
                        size = 0.46f + 0.14f * m_Chance.Next();
                    }
                    b.middle = b.middle + m_Lean * (b.middle.y / h);
                    const float w = size * rx * (slender ? 0.85f : 1.0f);
                    b.reach = Vector3(w, w * (slender ? 0.95f : 0.82f), w);
                    b.twist = m_Chance.Next() * kTwoPi;
                    b.lumps = 2.0f + std::floor(m_Chance.Next() * 3.0f);
                }
                break;
            }
        }
        // The crown's box: the leaves take their light and colour from where they are in it.
        for (int i = 0; i < m_Count; ++i)
        {
            const BlobPlan& b = m_Blob[i];
            m_Crown.Take(b.middle -
                         Vector3(b.reach.x, b.reach.y * (m_Spec.form == TreeForm::Tiered ? 0.1f : 0.8f), b.reach.z));
            m_Crown.Take(b.middle +
                         Vector3(b.reach.x, b.reach.y * (m_Spec.form == TreeForm::Tiered ? 1.0f : 1.0f), b.reach.z));
        }
    }

    uint32_t Leafy(const Vector3& place, Vector3& normal, float extra) const
    {
        LeafLook look = LookAt(m_Spec, m_Crown, place);
        normal = look.normal;
        return Shaded(look.color, look.shade * extra);
    }

    /// One blob: a lumpy, low-poly ball, flatter underneath, its normals the
    /// crown's leaning a little towards its own.
    void Blob(int i)
    {
        const BlobPlan& b = m_Blob[i];
        uint16_t first = 0;
        const auto corner = [&](float latitude, float longitude, bool keep)
        {
            const Vector3 unit(std::cos(latitude) * std::cos(longitude), std::sin(latitude),
                               -std::cos(latitude) * std::sin(longitude));
            const float lump = 1.0f + 0.16f * std::sin(b.lumps * longitude + b.twist) * std::cos(latitude) +
                               0.06f * std::sin(3.0f * latitude + b.twist);
            const float below = unit.y < 0.0f ? 0.7f : 1.0f;
            const Vector3 place =
                b.middle + Vector3(unit.x * b.reach.x, unit.y * b.reach.y * below, unit.z * b.reach.z) * lump;
            Vector3 crownNormal;
            const uint32_t color = Leafy(place, crownNormal, 0.92f);
            const Vector3 normal = (crownNormal * 0.7f + unit * 0.3f).Normalized();
            const uint16_t at = m_Builder.Corner(place, normal, 0.0f, 0.0f, color);
            if (keep)
            {
                first = at;
            }
            return at;
        };
        // Rings from just above the foot to just under the top, then the two poles.
        uint16_t rings = 0;
        for (int r = 0; r < kRings; ++r)
        {
            const float latitude = kPi * ((static_cast<float>(r) + 1.0f) / (kRings + 1.0f) - 0.5f);
            for (int s = 0; s <= kSides; ++s)
            {
                corner(latitude, static_cast<float>(s % kSides) * kTwoPi / kSides, r == 0 && s == 0);
            }
            if (r == 0)
            {
                rings = first;
            }
        }
        const uint16_t foot = corner(-kPi * 0.5f, 0.0f, false);
        const uint16_t top = corner(kPi * 0.5f, 0.0f, false);
        for (int r = 0; r + 1 < kRings; ++r)
        {
            for (int s = 0; s < kSides; ++s)
            {
                const uint16_t a = static_cast<uint16_t>(rings + r * (kSides + 1) + s);
                const uint16_t c = static_cast<uint16_t>(a + kSides + 1);
                m_Builder.Triangle(a, static_cast<uint16_t>(a + 1), c);
                m_Builder.Triangle(static_cast<uint16_t>(a + 1), static_cast<uint16_t>(c + 1), c);
            }
        }
        const uint16_t high = static_cast<uint16_t>(rings + (kRings - 1) * (kSides + 1));
        for (int s = 0; s < kSides; ++s)
        {
            m_Builder.Triangle(foot, static_cast<uint16_t>(rings + s + 1), static_cast<uint16_t>(rings + s));
            m_Builder.Triangle(static_cast<uint16_t>(high + s), static_cast<uint16_t>(high + s + 1), top);
        }
    }

    /// One tier of a pine: a cone with a jagged rim and a shallow hollow under it.
    void Tier(int i)
    {
        const BlobPlan& b = m_Blob[i];
        const Vector3 rim = b.middle;
        const Vector3 apex = rim + Vector3(0.0f, b.reach.y, 0.0f) + m_Lean * (rim.y / m_Height);
        const auto corner = [&](const Vector3& place, const Vector3& outward)
        {
            Vector3 crownNormal;
            const uint32_t color = Leafy(place, crownNormal, 1.0f);
            return m_Builder.Corner(place, (crownNormal * 0.6f + outward * 0.4f).Normalized(), 0.0f, 0.0f, color);
        };
        uint16_t outer = 0;
        uint16_t middle = 0;
        for (int ring = 0; ring < 2; ++ring)
        {
            for (int s = 0; s <= kTierSides; ++s)
            {
                const float a = static_cast<float>(s % kTierSides) * kTwoPi / kTierSides + b.twist;
                // The rim in points, as a bough's tips hang lower than between them.
                const bool tip = (s % kTierSides) % 2 == 0;
                const float reach = ring == 0 ? b.reach.x * (tip ? 1.0f : 0.8f) : b.reach.x * 0.52f;
                const float y = ring == 0 ? (tip ? -0.12f : 0.0f) * b.reach.y : 0.42f * b.reach.y;
                const Vector3 out(std::cos(a), 0.0f, -std::sin(a));
                const uint16_t at =
                    corner(rim + out * reach + Vector3(0.0f, y, 0.0f), (out + Vector3(0.0f, 0.7f, 0.0f)).Normalized());
                if (s == 0)
                {
                    (ring == 0 ? outer : middle) = at;
                }
            }
        }
        const uint16_t top = corner(apex, Vector3(0.0f, 1.0f, 0.0f));
        const uint16_t under = corner(rim + Vector3(0.0f, 0.18f * b.reach.y, 0.0f), Vector3(0.0f, -1.0f, 0.0f));
        for (int s = 0; s < kTierSides; ++s)
        {
            const uint16_t a = static_cast<uint16_t>(outer + s);
            const uint16_t c = static_cast<uint16_t>(middle + s);
            m_Builder.Triangle(a, static_cast<uint16_t>(a + 1), c);
            m_Builder.Triangle(static_cast<uint16_t>(a + 1), static_cast<uint16_t>(c + 1), c);
            m_Builder.Triangle(c, static_cast<uint16_t>(c + 1), top);
            m_Builder.Triangle(under, static_cast<uint16_t>(a + 1), a);
        }
    }

    /// A tube from `from` to `to`, its rings turned a little more each step.
    void Tube(const Vector3& from, const Vector3& to, float r0, float r1, int sides, int steps, float flare)
    {
        const Vector3 along = to - from;
        const Vector3 z = along.Normalized();
        Vector3 x = Vector3(0.0f, 1.0f, 0.0f).Cross(z);
        x = x.LengthSquared() > 1e-6f ? x.Normalized() : Vector3(1.0f, 0.0f, 0.0f);
        const Vector3 y = z.Cross(x);
        uint16_t last = 0;
        for (int k = 0; k <= steps; ++k)
        {
            const float t = static_cast<float>(k) / static_cast<float>(steps);
            const float radius = (r0 + (r1 - r0) * t) * (1.0f + flare * std::max(1.0f - t * 3.0f, 0.0f));
            const float turn = m_Twist * t;
            const float shade = 0.62f + 0.38f * t;
            const uint32_t color = Shaded(m_Spec.bark, shade);
            uint16_t first = 0;
            for (int s = 0; s <= sides; ++s)
            {
                const float a = static_cast<float>(s % sides) * kTwoPi / static_cast<float>(sides) + turn;
                const Vector3 out = x * std::cos(a) + y * std::sin(a);
                const uint16_t at =
                    m_Builder.Corner(from + along * t + out * radius, out,
                                     static_cast<float>(s) / static_cast<float>(sides), t * 2.0f, color);
                if (s == 0)
                {
                    first = at;
                }
            }
            if (k > 0)
            {
                for (int s = 0; s < sides; ++s)
                {
                    const uint16_t a = static_cast<uint16_t>(last + s);
                    const uint16_t c = static_cast<uint16_t>(first + s);
                    m_Builder.Triangle(a, c, static_cast<uint16_t>(a + 1));
                    m_Builder.Triangle(static_cast<uint16_t>(a + 1), c, static_cast<uint16_t>(c + 1));
                }
            }
            last = first;
        }
    }

    /// The trunk, thick and tapered with a slight twist, and a limb up into
    /// each blob that does not sit on it.
    void Wood()
    {
        const Vector3 foot(0.0f, -0.03f * m_Height, 0.0f);
        const Vector3 top = Vector3(0.0f, m_TrunkTop, 0.0f) + m_Lean * (m_TrunkTop / m_Height);
        const bool tiered = m_Spec.form == TreeForm::Tiered;
        Tube(foot, top, m_TrunkRadius, m_TrunkRadius * (tiered ? 0.25f : 0.62f), 6, tiered ? 4 : 3, 0.5f);
        if (tiered)
        {
            return;
        }
        for (int i = 0; i < m_Count; ++i)
        {
            const BlobPlan& b = m_Blob[i];
            const Vector3 to = top + (b.middle - top) * 0.72f;
            if ((to - top).LengthSquared() < m_TrunkRadius * m_TrunkRadius * 4.0f)
            {
                continue;
            }
            Tube(top - Vector3(0.0f, m_TrunkRadius, 0.0f), to, m_TrunkRadius * 0.55f, m_TrunkRadius * 0.22f, 5, 1,
                 0.0f);
        }
    }

    /// The leaf cards: a cloud of them over every blob, overlapping, each
    /// facing out of the blob and turned its own way in its plane, set a
    /// little into the blob so no edge of it shows. The far set is fewer and
    /// larger, drawn further into the blob by as much.
    void Leaves(bool far)
    {
        const float grow = far ? 1.45f : 1.0f;
        int card = 0;
        for (int i = 0; i < m_Count; ++i)
        {
            const BlobPlan& b = m_Blob[i];
            if (m_Spec.form == TreeForm::Tiered)
            {
                // A pine's: a dense fringe hanging from each tier's rim, and a ring
                // higher up its cone.
                for (int ring = 0; ring < 2; ++ring)
                {
                    const int around = ring == 0 ? 14 : 8;
                    for (int s = 0; s < around; ++s, ++card)
                    {
                        if (far && Roll(card, m_Spec.seed, 1401) > 0.45f)
                        {
                            continue;
                        }
                        const float a = (static_cast<float>(s) + 0.5f * static_cast<float>(ring) +
                                         Roll(card, m_Spec.seed, 1405) * 0.4f) *
                                            kTwoPi / static_cast<float>(around) +
                                        b.twist;
                        const Vector3 out(std::cos(a), 0.0f, -std::sin(a));
                        const Vector3 side(-out.z, 0.0f, out.x);
                        const float reach = b.reach.x * (ring == 0 ? 0.9f : 0.55f);
                        const float size = b.reach.x * (ring == 0 ? 0.5f : 0.38f) * grow * m_Spec.leafSize;
                        // Hanging out and down from the rim, as boughs do.
                        const Vector3 hang = (out * 0.75f - Vector3(0.0f, 0.65f, 0.0f)).Normalized();
                        const Vector3 top = b.middle + out * reach * (far ? 0.85f : 1.0f) +
                                            Vector3(0.0f, (ring == 0 ? 0.06f : 0.45f) * b.reach.y, 0.0f);
                        Vector3 normal;
                        const uint32_t color = Leafy(top, normal, 0.95f);
                        CardAt(top + hang * size, side * (size * 0.55f), hang * -size, normal, color);
                    }
                }
                continue;
            }
            // Points spread evenly over the blob (a Fibonacci sphere), the more the larger it is.
            const float size0 = (b.reach.x + b.reach.y) * 0.5f;
            const int count = std::clamp(static_cast<int>(34.0f * size0 / (0.17f * m_Height) + 0.5f), 14, 44);
            for (int k = 0; k < count; ++k, ++card)
            {
                const float y = 1.0f - 2.0f * (static_cast<float>(k) + 0.5f) / static_cast<float>(count);
                if (y < -0.55f)
                {
                    continue;  // under the blob: seen only from beneath, and the blob is there
                }
                const float ring = std::sqrt(std::max(1.0f - y * y, 0.0f));
                const float longitude = static_cast<float>(k) * 2.39996323f + b.twist;
                const Vector3 unit(ring * std::cos(longitude), y, -ring * std::sin(longitude));
                const float below = unit.y < 0.0f ? 0.7f : 1.0f;
                const Vector3 surface =
                    b.middle + Vector3(unit.x * b.reach.x, unit.y * b.reach.y * below, unit.z * b.reach.z);
                if (m_Crown.Within(surface).Length() < 0.5f)
                {
                    continue;  // deep in the crown: other blobs hide it
                }
                if (far && Roll(card, m_Spec.seed, 1403) > 0.45f)
                {
                    continue;
                }
                const float size = size0 * 0.72f * grow * m_Spec.leafSize * (0.85f + 0.3f * Roll(card, m_Spec.seed, 1404));
                const Vector3 middle = surface + unit * (size * (far ? -0.2f : 0.06f));
                Vector3 normal;
                const uint32_t color = Leafy(surface, normal, 1.0f);
                // Facing out of the blob, turned its own way in its plane.
                Vector3 across = Vector3(0.0f, 1.0f, 0.0f).Cross(unit);
                across = across.LengthSquared() > 1e-6f ? across.Normalized() : Vector3(1.0f, 0.0f, 0.0f);
                const Vector3 up = unit.Cross(across);
                const float turn = Roll(card, m_Spec.seed, 1406) * kTwoPi;
                const Vector3 a = across * std::cos(turn) + up * std::sin(turn);
                const Vector3 u = up * std::cos(turn) - across * std::sin(turn);
                CardAt(middle - u * (size * 0.5f), a * (size * 0.5f), u * size, normal, color);
            }
        }
    }

    void CardAt(const Vector3& foot, const Vector3& across, const Vector3& up, const Vector3& normal, uint32_t color)
    {
        const uint32_t footColor = color;
        const uint16_t a = m_Builder.Corner(foot - across, normal, 0.0f, 0.0f, footColor);
        const uint16_t b = m_Builder.Corner(foot + across, normal, 1.0f, 0.0f, footColor);
        const uint16_t c = m_Builder.Corner(foot + across + up, normal, 1.0f, 1.0f, color);
        const uint16_t d = m_Builder.Corner(foot - across + up, normal, 0.0f, 1.0f, color);
        m_Builder.Triangle(a, b, c);
        m_Builder.Triangle(a, c, d);
    }

    const TreeSpec& m_Spec;
    Builder& m_Builder;
    Part m_Part;
    Chance m_Chance;
    Crown m_Crown;
    BlobPlan m_Blob[kMaxBlobs];
    int m_Count = 1;
    float m_Height = 10.0f;
    float m_TrunkTop = 4.0f;
    float m_TrunkRadius = 0.4f;
    float m_Twist = 0.0f;
    Vector3 m_Lean;
};

/// A stylised tree into `outMesh`, in the parts a branching one has: its blobs
/// as the hull, then its wood, its leaf cards and its far ones.
bool GrowStylised(const TreeSpec& spec, TreeMesh& outMesh)
{
    constexpr Part kParts[3] = { Part::Limbs, Part::Leaves, Part::FarLeaves };
    Builder counter;
    Stylised(spec, counter, Part::Survey).Blobs();
    const uint32_t hull = counter.IndexCount();
    uint32_t counted[3] = { 0, 0, 0 };
    for (int part = 0; part < 3; ++part)
    {
        const uint32_t before = counter.IndexCount();
        Stylised(spec, counter, kParts[part]).Grow();
        counted[part] = counter.IndexCount() - before;
    }
    if (counter.VertexCount() > 65535u || !outMesh.vertices.Allocate(counter.VertexCount(), Deki::Memory::External) ||
        !outMesh.indices.Allocate(counter.IndexCount(), Deki::Memory::External))
    {
        DEKI_LOG_ERROR("deki-trees: no room for a tree of %u corners", static_cast<unsigned>(counter.VertexCount()));
        return false;
    }
    Builder writer(outMesh.vertices.Data(), outMesh.indices.Data());
    Stylised(spec, writer, Part::Survey).Blobs();
    for (int part = 0; part < 3; ++part)
    {
        Stylised(spec, writer, kParts[part]).Grow();
    }
    outMesh.hullIndices = hull;
    outMesh.limbIndices = hull + counted[0];
    outMesh.woodIndices = hull + counted[0];
    outMesh.leafIndices = counted[1];
    outMesh.farLeafIndices = counted[2];
    outMesh.boundsMin = writer.Min();
    outMesh.boundsMax = writer.Max();
    return true;
}

}  // namespace

TreeSpec PresetSpec(TreePreset preset)
{
    TreeSpec spec;
    StemLevel& trunk = spec.level[0];
    StemLevel& branch = spec.level[1];
    StemLevel& twig = spec.level[2];
    switch (preset)
    {
        case TreePreset::Broadleaf:
        case TreePreset::Maple:
            spec.seed = preset == TreePreset::Maple ? 23 : 17;
            spec.form = TreeForm::Round;
            spec.scale = preset == TreePreset::Maple ? 10.0f : 11.5f;
            spec.scaleV = 1.0f;
            spec.ratio = 0.03f;
            spec.blobs = 5;
            spec.leafSize = 1.0f;
            if (preset == TreePreset::Maple)
            {
                spec.leafDark = TreeColor{ 128, 46, 22 };
                spec.leafLight = TreeColor{ 236, 142, 44 };
                spec.bark = TreeColor{ 78, 62, 54 };
            }
            else
            {
                spec.leafDark = TreeColor{ 38, 92, 46 };
                spec.leafLight = TreeColor{ 150, 196, 70 };
                spec.bark = TreeColor{ 96, 76, 58 };
            }
            break;
        case TreePreset::Birch:
            spec.seed = 31;
            spec.form = TreeForm::Round;
            spec.scale = 12.5f;
            spec.scaleV = 1.5f;
            spec.ratio = 0.015f;  // slender: a birch's trunk and crown
            spec.blobs = 6;
            spec.leafSize = 0.9f;
            spec.leafDark = TreeColor{ 62, 112, 48 };
            spec.leafLight = TreeColor{ 176, 210, 92 };
            spec.bark = TreeColor{ 214, 210, 196 };
            break;
        case TreePreset::Poplar:
            spec.seed = 41;
            spec.form = TreeForm::Columnar;
            spec.scale = 15.0f;
            spec.scaleV = 2.0f;
            spec.blobs = 4;
            spec.leafSize = 0.9f;
            spec.leafDark = TreeColor{ 44, 96, 52 };
            spec.leafLight = TreeColor{ 140, 186, 76 };
            spec.bark = TreeColor{ 118, 108, 92 };
            break;
        case TreePreset::Pine:
            spec.seed = 53;
            spec.form = TreeForm::Tiered;
            spec.leafLay = LeafLay::Fronds;
            spec.scale = 15.0f;
            spec.scaleV = 2.0f;
            spec.blobs = 5;
            spec.leafSize = 1.0f;
            spec.leafDark = TreeColor{ 26, 62, 52 };
            spec.leafLight = TreeColor{ 70, 128, 86 };
            spec.bark = TreeColor{ 84, 64, 52 };
            break;
        case TreePreset::Aspen:
            spec.seed = 7;
            spec.shape = CrownShape::TendFlame;
            spec.baseSize = 0.4f;
            spec.scale = 13.0f;
            spec.scaleV = 1.5f;
            spec.levels = 3;
            spec.ratio = 0.016f;
            spec.ratioPower = 1.2f;
            spec.flare = 0.6f;
            trunk = StemLevel{ 0, 0, 0, 0, 0, 1.0f, 0.0f, 1.0f, 0.0f, 0, 0, 5, 0, 0, 20 };
            branch = StemLevel{ 60, -50, 140, 0, 26, 0.3f, 0.0f, 1.0f, 0.0f, 0, 0, 4, -40, 0, 50 };
            twig = StemLevel{ 45, 10, 140, 0, 5, 0.6f, 0.0f, 1.0f, 0.0f, 0, 0, 2, -40, 0, 75 };
            spec.attractionUp = 0.5f;
            spec.leaves = 3;
            spec.leafSize = 1.3f;
            spec.masses = 6;
            spec.leafDark = TreeColor{ 52, 92, 48 };
            spec.leafLight = TreeColor{ 150, 188, 78 };
            spec.bark = TreeColor{ 176, 172, 158 };
            break;
        case TreePreset::Tupelo:
            spec.seed = 3;
            spec.shape = CrownShape::TaperedCylindrical;
            spec.baseSize = 0.25f;
            spec.scale = 15.0f;
            spec.scaleV = 2.0f;
            spec.levels = 3;
            spec.ratio = 0.017f;
            spec.ratioPower = 1.3f;
            spec.flare = 1.0f;
            trunk = StemLevel{ 0, 0, 0, 0, 0, 1.0f, 0.0f, 1.1f, 0.0f, 0, 0, 6, 0, 0, 40 };
            branch = StemLevel{ 60, -40, 140, 0, 28, 0.3f, 0.05f, 1.0f, 0.0f, 0, 0, 4, 0, 0, 90 };
            twig = StemLevel{ 30, 10, 140, 0, 5, 0.6f, 0.1f, 1.0f, 0.0f, 0, 0, 2, 10, 0, 150 };
            spec.attractionUp = 0.5f;
            spec.leaves = 3;
            spec.leafSize = 1.45f;
            spec.masses = 7;
            spec.leafDark = TreeColor{ 40, 82, 50 };
            spec.leafLight = TreeColor{ 118, 170, 72 };
            spec.bark = TreeColor{ 84, 70, 58 };
            break;
        case TreePreset::Fir:
            spec.seed = 5;
            spec.shape = CrownShape::Conical;
            spec.baseSize = 0.2f;
            spec.scale = 16.0f;
            spec.scaleV = 1.5f;
            spec.levels = 2;
            spec.ratio = 0.017f;
            spec.ratioPower = 1.3f;
            spec.flare = 0.7f;
            trunk = StemLevel{ 0, 0, 0, 0, 0, 1.0f, 0.0f, 1.0f, 0.0f, 0, 0, 6, 0, 0, 8 };
            branch = StemLevel{ 86, -22, 137, 12, 56, 0.3f, 0.03f, 1.0f, 0.0f, 0, 0, 4, -18, 26, 14 };
            spec.leafLay = LeafLay::Fronds;
            spec.leaves = 6;
            spec.leafSize = 1.7f;
            spec.leafDark = TreeColor{ 31, 65, 56 };
            spec.leafLight = TreeColor{ 76, 134, 88 };
            spec.bark = TreeColor{ 76, 62, 52 };
            break;
        case TreePreset::Custom:
        case TreePreset::Oak:
            spec.seed = 11;
            spec.shape = CrownShape::Hemispherical;
            spec.baseSize = 0.3f;
            spec.scale = 12.0f;
            spec.scaleV = 1.0f;
            spec.levels = 3;
            spec.ratio = 0.03f;
            spec.ratioPower = 1.25f;
            spec.flare = 1.2f;
            spec.baseSplits = 1;
            trunk = StemLevel{ 0, 0, 0, 0, 0, 0.85f, 0.0f, 0.95f, 0.25f, 28, 8, 6, 0, 0, 55 };
            branch = StemLevel{ 52, -24, 100, 20, 15, 0.62f, 0.08f, 1.0f, 0.12f, 22, 8, 4, 34, -52, 70 };
            twig = StemLevel{ 48, 12, 140, 0, 6, 0.4f, 0.06f, 1.0f, 0.0f, 0, 0, 2, 0, 0, 40 };
            spec.attractionUp = 0.6f;
            spec.leaves = 4;
            spec.leafSize = 1.7f;
            spec.masses = 8;
            break;
    }
    return spec;
}

bool GrowTree(const TreeSpec& spec, TreeMesh& outMesh)
{
    const TreeSpec bounded = Bounded(spec);
    if (bounded.form != TreeForm::Branching)
    {
        if (!GrowStylised(bounded, outMesh))
        {
            return false;
        }
        Shuffle(outMesh, bounded.seed);
        return true;
    }
    constexpr Part kParts[4] = { Part::Limbs, Part::Twigs, Part::Leaves, Part::FarLeaves };

    // The crown first: one growing finds the box round the leaves, a second
    // how far they reach in each part of it and where each cluster is, which
    // gives the masses.
    Crown crown;
    Deki::Buffer<Vector3> places;
    for (int pass = 0; pass < 2; ++pass)
    {
        Builder nothing;
        Growth survey(bounded, nothing, Part::Survey, crown);
        if (pass == 1 && places.Count() > 0)
        {
            survey.Collect(places.Data());
        }
        survey.Grow();
        crown = survey.Found();
        if (pass == 0 && bounded.masses > 0 && survey.Clusters() > 0 &&
            !places.Allocate(static_cast<size_t>(survey.Clusters()), Deki::Memory::External))
        {
            DEKI_LOG_ERROR("deki-trees: no room to find the crown's masses; the tree grows without them");
        }
    }
    crown.Settle();
    FindMasses(crown, places.Data(), static_cast<int>(places.Count()), bounded.masses, bounded.leafSize);

    // Then once to count, so the buffers are the tree's exact size, and once
    // to fill them.
    Builder counter;
    GrowHull(bounded, crown, counter);
    GrowMasses(bounded, crown, counter);
    const uint32_t hull = counter.IndexCount();
    uint32_t counted[4] = { 0, 0, 0, 0 };
    for (int part = 0; part < 4; ++part)
    {
        const uint32_t before = counter.IndexCount();
        Growth(bounded, counter, kParts[part], crown).Grow();
        counted[part] = counter.IndexCount() - before;
    }
    if (counter.VertexCount() > 65535u)
    {
        DEKI_LOG_ERROR("deki-trees: a tree of %u corners is more than a mesh holds; give it fewer branches or leaves",
                       static_cast<unsigned>(counter.VertexCount()));
        return false;
    }
    if (!outMesh.vertices.Allocate(counter.VertexCount(), Deki::Memory::External) ||
        !outMesh.indices.Allocate(counter.IndexCount(), Deki::Memory::External))
    {
        DEKI_LOG_ERROR("deki-trees: no room for a tree of %u corners and %u triangles",
                       static_cast<unsigned>(counter.VertexCount()), static_cast<unsigned>(counter.IndexCount() / 3));
        return false;
    }

    Builder writer(outMesh.vertices.Data(), outMesh.indices.Data());
    GrowHull(bounded, crown, writer);
    GrowMasses(bounded, crown, writer);
    for (int part = 0; part < 4; ++part)
    {
        Growth(bounded, writer, kParts[part], crown).Grow();
    }
    outMesh.hullIndices = hull;
    outMesh.limbIndices = hull + counted[0];
    outMesh.woodIndices = hull + counted[0] + counted[1];
    outMesh.leafIndices = counted[2];
    outMesh.farLeafIndices = counted[3];
    outMesh.boundsMin = writer.Min();
    outMesh.boundsMax = writer.Max();

    Shuffle(outMesh, bounded.seed);
    return true;
}

bool PaintLeafTexture(Deki::Buffer<uint8_t>& outPixels)
{
    const int size = kLeafTextureSize;
    if (!outPixels.Allocate(static_cast<size_t>(size) * size, Deki::Memory::External))
    {
        DEKI_LOG_ERROR("deki-trees: no room for the leaves' texture");
        return false;
    }
    uint8_t* pixels = outPixels.Data();
    const float middle = static_cast<float>(size) * 0.5f;
    const auto paint = [pixels, size](int x, int y) { pixels[static_cast<size_t>(y) * size + x] = 255; };

    // Six sprays of leaves off the middle, each its own size: the outline is never a circle.
    constexpr int kSprays = 6;
    float sprayX[kSprays];
    float sprayY[kSprays];
    float sprayRadius[kSprays];
    for (int i = 0; i < kSprays; ++i)
    {
        const float angle = static_cast<float>(i) * kTwoPi / kSprays + Roll(i, 1, 951) * 0.8f;
        const float distance = middle * (0.16f + 0.22f * Roll(i, 2, 952));
        sprayX[i] = middle + std::cos(angle) * distance;
        sprayY[i] = middle + std::sin(angle) * distance;
        sprayRadius[i] = middle * (0.28f + 0.16f * Roll(i, 3, 953));
    }
    // Each spray's heart is solid.
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            for (int i = 0; i < kSprays; ++i)
            {
                const float dx = static_cast<float>(x) + 0.5f - sprayX[i];
                const float dy = static_cast<float>(y) + 0.5f - sprayY[i];
                if (dx * dx + dy * dy < sprayRadius[i] * sprayRadius[i] * 0.3f)
                {
                    paint(x, y);
                }
            }
        }
    }
    // Small leaves round each heart, pointing outwards.
    constexpr int kLeaves = 300;
    for (int i = 0; i < kLeaves; ++i)
    {
        const int spray = i % kSprays;
        const float angle = Roll(i, 1, 921) * kTwoPi;
        const float distance = sprayRadius[spray] * std::sqrt(Roll(i, 2, 922));
        const float leafX = sprayX[spray] + std::cos(angle) * distance;
        const float leafY = sprayY[spray] + std::sin(angle) * distance;
        const float pointing = std::atan2(leafY - middle, leafX - middle) + (Roll(i, 3, 923) - 0.5f) * 2.0f;
        const float length = middle * (0.08f + 0.05f * Roll(i, 4, 924));
        const float width = length * 0.46f;
        const float cosine = std::cos(pointing);
        const float sine = std::sin(pointing);
        const int reach = static_cast<int>(length) + 2;
        for (int dy = -reach; dy <= reach; ++dy)
        {
            for (int dx = -reach; dx <= reach; ++dx)
            {
                const int x = static_cast<int>(std::floor(leafX + static_cast<float>(dx)));
                const int y = static_cast<int>(std::floor(leafY + static_cast<float>(dy)));
                if (x < 2 || y < 2 || x >= size - 2 || y >= size - 2)
                {
                    continue;
                }
                const float along = (static_cast<float>(dx) * cosine + static_cast<float>(dy) * sine) / length;
                const float aside = (-static_cast<float>(dx) * sine + static_cast<float>(dy) * cosine) / width;
                if (along < -1.0f || along > 1.0f)
                {
                    continue;
                }
                // Rounder at the stalk, pointed at the tip.
                const float outline = (1.0f - along * along) * (along > 0.0f ? 1.0f - 0.5f * along * along : 1.0f);
                const float edge = std::fabs(aside) / std::max(outline, 0.001f);
                if (edge <= 1.0f)
                {
                    paint(x, y);
                }
            }
        }
    }
    return true;
}

}  // namespace DekiTrees
