#pragma once

// The equations of Weber and Penn's model ("Creation and Rendering of
// Realistic Trees", SIGGRAPH 1995), each as the paper gives it, so the
// grower and its tests share one statement of the model. They say how long,
// how thick, how many and at what angle; how a stem is drawn, cut into a
// mesh and lit is the grower's.
//
// Lengths are in the object's units, angles in degrees unless named radians,
// `along` a stem from 0 at its foot to 1 at its tip, and `offset` a child's
// distance from its parent's foot.

#include "TreeGenerator.h"

#include <algorithm>
#include <cmath>

namespace DekiTrees::Equations
{

constexpr float kPi = 3.14159265f;

/// The paper's ShapeRatio: a branch's length, of the longest, `ratio` of
/// the way from the crown's top (0) to its foot (1).
inline float ShapeRatio(CrownShape shape, float ratio)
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

/// The paper's nTaper: a stem of `radius` at its foot and `length` long,
/// its radius `along` it. 0 to 1 tapers from a cylinder to a cone; 1 to 2
/// rounds the tip off, to a half sphere at 2; 2 to 3 makes it a string of
/// beads, as deep as the number past 2.
inline float TaperedRadius(float radius, float length, float taper, float along)
{
    const float unit = taper < 1.0f ? taper : (taper < 2.0f ? 2.0f - taper : 0.0f);
    const float tapered = radius * (1.0f - unit * along);
    if (taper < 1.0f)
    {
        return tapered;
    }
    const float fromTip = (1.0f - along) * length;
    const float depth = (taper < 2.0f || fromTip < tapered) ? 1.0f : taper - 2.0f;
    const float inBead =
        taper < 2.0f ? fromTip : std::fabs(fromTip - 2.0f * tapered * std::floor(fromTip / (2.0f * tapered) + 0.5f));
    if (taper < 2.0f && inBead >= tapered)
    {
        return tapered;
    }
    const float under = tapered * tapered - (inBead - tapered) * (inBead - tapered);
    return (1.0f - depth) * tapered + depth * std::sqrt(std::max(under, 0.0f));
}

/// The paper's Flare: how many times wider the trunk is `along` it, from
/// 1 + flare * 0.99 at the ground to 1 an eighth of the way up and above.
inline float TrunkFlare(float flare, float along)
{
    const float y = std::max(1.0f - 8.0f * along, 0.0f);
    return flare * (std::pow(100.0f, y) - 1.0f) / 100.0f + 1.0f;
}

/// A branch's length, on a trunk `trunkLength` long with `bare` of it
/// carrying nothing: the longest a branch may be (`lengthChildMax` of the
/// trunk) by the crown's shape where it grows.
inline float BranchLength(float trunkLength, float bare, float offset, float lengthChildMax, CrownShape shape)
{
    const float grows = std::max(trunkLength - bare, 0.001f);
    return trunkLength * lengthChildMax * ShapeRatio(shape, (trunkLength - offset) / grows);
}

/// A stem's length past the branches: `lengthChildMax` of what its parent
/// has beyond it, counted from 0.6 of the way to where it grows.
inline float TwigLength(float parentLength, float offset, float lengthChildMax)
{
    return lengthChildMax * (parentLength - 0.6f * offset);
}

/// A child's radius: its parent's, by the power `ratioPower` of how long it
/// is of its parent.
inline float ChildRadius(float parentRadius, float parentLength, float childLength, float ratioPower)
{
    return parentRadius * std::pow(childLength / parentLength, ratioPower);
}

/// How many twigs a branch carries, of `branches`: fewer the shorter the
/// branch is of the longest a branch may be.
inline float StemsOnABranch(int32_t branches, float length, float trunkLength, float lengthChildMax)
{
    return static_cast<float>(branches) * (0.2f + 0.8f * (length / trunkLength) / std::max(lengthChildMax, 0.01f));
}

/// How many stems a twig carries, of `branches`: half as many at its
/// parent's tip as at its foot.
inline float StemsOnATwig(int32_t branches, float offset, float parentLength)
{
    return static_cast<float>(branches) * (1.0f - 0.5f * offset / parentLength);
}

/// With a negative nDownAngleV: a child's lean from its parent by where it
/// grows on it, `downAngleV` more at the foot of the part that carries and
/// `downAngleV` less at the tip.
inline float DownAngleByPlace(float downAngle, float downAngleV, float parentLength, float bare, float offset)
{
    const float grows = std::max(parentLength - bare, 0.001f);
    return downAngle + downAngleV * (1.0f - 2.0f * ShapeRatio(CrownShape::Conical, (parentLength - offset) / grows));
}

/// How far a stem of `segments` bends at the start of `segment`: `curve`
/// over its length, or `curve` over its first half and `curveBack` over its
/// second when curveBack is not 0.
inline float CurveStep(float curve, float curveBack, int segment, int segments)
{
    return curveBack == 0.0f ? curve / static_cast<float>(segments)
                             : (segment < (segments + 1) / 2 ? curve : curveBack) / (static_cast<float>(segments) * 0.5f);
}

/// The paper's AttractionUp: how far a twig of `segments` turns up at each
/// segment, in radians, by how far it leans from upright (`declination`) and
/// how its side faces up (`orientation`), both in radians.
inline float AttractionStep(float attractionUp, float declination, float orientation, int segments)
{
    return attractionUp * declination * std::cos(orientation) / static_cast<float>(segments);
}

/// How far a fork leans from the stem it splits from: the split angle less
/// how far the stem leans already, never below 0. Degrees.
inline float SplitLean(float splitAngle, float declination)
{
    return std::max(splitAngle - declination, 0.0f);
}

}  // namespace DekiTrees::Equations
