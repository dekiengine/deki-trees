// Weber and Penn's equations, checked against the paper's own statement of
// them with numbers worked by hand: how the crown's shape sets a branch's
// length, how a child's length, radius and count follow its parent's, how a
// stem tapers and flares, how it bends, turns up and forks. How a tree is
// cut into a mesh may change from release to release; these are the model.

#include "TreeEquations.h"

#include <gtest/gtest.h>

#include <cmath>

namespace
{

namespace E = DekiTrees::Equations;
using DekiTrees::CrownShape;

constexpr float kNear = 1e-5f;
constexpr float kPi = 3.14159265f;

// The paper's table of shapes, at the crown's top (0), middle and foot (1).
TEST(TreeEquations, EachCrownShapeSetsBranchLengthAsThePaperTabulates)
{
    struct Row
    {
        CrownShape shape;
        float top, middle, foot;
    };
    const Row rows[] = {
        { CrownShape::Conical, 0.2f, 0.6f, 1.0f },                        // 0.2 + 0.8r
        { CrownShape::Spherical, 0.2f, 1.0f, 0.2f },                      // 0.2 + 0.8 sin(pi r)
        { CrownShape::Hemispherical, 0.2f, 0.765685f, 1.0f },             // 0.2 + 0.8 sin(pi r / 2)
        { CrownShape::Cylindrical, 1.0f, 1.0f, 1.0f },                    // 1
        { CrownShape::TaperedCylindrical, 0.5f, 0.75f, 1.0f },            // 0.5 + 0.5r
        { CrownShape::Flame, 0.0f, 0.714286f, 0.0f },                     // r/0.7, then (1-r)/0.3
        { CrownShape::InverseConical, 1.0f, 0.6f, 0.2f },                 // 1 - 0.8r
        { CrownShape::TendFlame, 0.5f, 0.857143f, 0.5f },                 // 0.5 + 0.5 r/0.7, then 0.5 + 0.5 (1-r)/0.3
    };
    for (const Row& row : rows)
    {
        SCOPED_TRACE(static_cast<int>(row.shape));
        EXPECT_NEAR(E::ShapeRatio(row.shape, 0.0f), row.top, kNear);
        EXPECT_NEAR(E::ShapeRatio(row.shape, 0.5f), row.middle, kNear);
        EXPECT_NEAR(E::ShapeRatio(row.shape, 1.0f), row.foot, kNear);
    }
}

TEST(TreeEquations, AFlameIsWidestSevenTenthsDownItsCrown)
{
    EXPECT_NEAR(E::ShapeRatio(CrownShape::Flame, 0.7f), 1.0f, kNear);
    EXPECT_NEAR(E::ShapeRatio(CrownShape::Flame, 0.85f), 0.5f, kNear);
    EXPECT_NEAR(E::ShapeRatio(CrownShape::TendFlame, 0.7f), 1.0f, kNear);
    EXPECT_NEAR(E::ShapeRatio(CrownShape::TendFlame, 0.85f), 0.75f, kNear);
}

TEST(TreeEquations, APlaceOffTheCrownCountsAsItsNearestEnd)
{
    EXPECT_EQ(E::ShapeRatio(CrownShape::Conical, -0.5f), E::ShapeRatio(CrownShape::Conical, 0.0f));
    EXPECT_EQ(E::ShapeRatio(CrownShape::Conical, 1.5f), E::ShapeRatio(CrownShape::Conical, 1.0f));
}

// length_child = length_trunk * length_child,max * ShapeRatio(Shape,
//     (length_trunk - offset_child) / (length_trunk - length_base))
TEST(TreeEquations, ABranchIsAsLongAsTheCrownsShapeSaysWhereItGrows)
{
    // A trunk 10 long, bare for 2, branches at most half of it.
    EXPECT_NEAR(E::BranchLength(10.0f, 2.0f, 6.0f, 0.5f, CrownShape::Conical), 3.0f, kNear);         // r 0.5: 0.6
    EXPECT_NEAR(E::BranchLength(10.0f, 2.0f, 2.0f, 0.5f, CrownShape::Hemispherical), 5.0f, kNear);   // r 1: the longest
    EXPECT_NEAR(E::BranchLength(10.0f, 2.0f, 10.0f, 0.5f, CrownShape::Hemispherical), 1.0f, kNear);  // r 0: a fifth
}

// length_child = length_child,max * (length_parent - 0.6 offset_child)
TEST(TreeEquations, ATwigIsAShareOfWhatItsParentHasBeyondIt)
{
    EXPECT_NEAR(E::TwigLength(4.0f, 0.0f, 0.5f), 2.0f, kNear);
    EXPECT_NEAR(E::TwigLength(4.0f, 1.0f, 0.5f), 1.7f, kNear);
    EXPECT_NEAR(E::TwigLength(4.0f, 4.0f, 0.5f), 0.8f, kNear);
}

// radius_child = radius_parent * (length_child / length_parent) ^ RatioPower
TEST(TreeEquations, AChildIsAsThickAsItsLengthByRatioPower)
{
    EXPECT_NEAR(E::ChildRadius(0.2f, 10.0f, 5.0f, 1.0f), 0.1f, kNear);
    EXPECT_NEAR(E::ChildRadius(0.2f, 10.0f, 5.0f, 2.0f), 0.05f, kNear);
    EXPECT_NEAR(E::ChildRadius(0.2f, 10.0f, 10.0f, 1.7f), 0.2f, kNear);
}

// stems = stems_max * (0.2 + 0.8 * (length_child / length_parent) / length_child,max)
TEST(TreeEquations, AShortBranchCarriesFewerTwigs)
{
    // On a trunk 10 long, branches at most half of it, 10 twigs at most.
    EXPECT_NEAR(E::StemsOnABranch(10, 5.0f, 10.0f, 0.5f), 10.0f, kNear);  // the longest: all of them
    EXPECT_NEAR(E::StemsOnABranch(10, 2.5f, 10.0f, 0.5f), 6.0f, kNear);
    EXPECT_NEAR(E::StemsOnABranch(10, 0.0f, 10.0f, 0.5f), 2.0f, kNear);   // never fewer than a fifth
}

// stems = stems_max * (1 - 0.5 * offset_child / length_parent)
TEST(TreeEquations, ATwigCarriesHalfAsManyAtItsParentsTip)
{
    EXPECT_NEAR(E::StemsOnATwig(10, 0.0f, 4.0f), 10.0f, kNear);
    EXPECT_NEAR(E::StemsOnATwig(10, 2.0f, 4.0f), 7.5f, kNear);
    EXPECT_NEAR(E::StemsOnATwig(10, 4.0f, 4.0f), 5.0f, kNear);
}

// With a negative nDownAngleV: downangle = nDownAngle + nDownAngleV *
//     (1 - 2 ShapeRatio(conical, (length_parent - offset) / (length_parent - base)))
TEST(TreeEquations, ANegativeDownAngleVLeansChildrenMoreLowAndLessHigh)
{
    // 60 degrees, -30 of it by place, on a parent 10 long bare for 2.
    EXPECT_NEAR(E::DownAngleByPlace(60.0f, -30.0f, 10.0f, 2.0f, 2.0f), 90.0f, kNear);   // the crown's foot
    EXPECT_NEAR(E::DownAngleByPlace(60.0f, -30.0f, 10.0f, 2.0f, 10.0f), 42.0f, kNear);  // the tip: ShapeRatio 0.2
    EXPECT_NEAR(E::DownAngleByPlace(60.0f, -30.0f, 10.0f, 2.0f, 6.0f), 66.0f, kNear);
}

// nTaper 0 to 1: a cylinder to a cone. radius_z = radius_stem * (1 - unit_taper * Z)
TEST(TreeEquations, ATaperUpToOneThinsAStemInAStraightLine)
{
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 0.0f, 0.7f), 1.0f, kNear);
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 0.5f, 0.5f), 0.75f, kNear);
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 0.5f, 1.0f), 0.5f, kNear);
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 1.0f, 0.5f), 0.5f, kNear);
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 1.0f, 1.0f), 0.0f, kNear);
}

// nTaper 1 to 2: unit_taper = 2 - nTaper, and the tip rounded off by a
// circle as wide as the stem is there.
TEST(TreeEquations, ATaperBetweenOneAndTwoRoundsTheTipOff)
{
    // Far from the tip it is the straight taper: 1 - 0.5 * 0.5.
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 1.5f, 0.5f), 0.75f, kNear);
    // Within its radius of the tip it is a circle that closes to a point:
    // 0.1 from the tip, of a stem 0.505 there, sqrt(0.505^2 - 0.405^2).
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 1.5f, 0.99f), std::sqrt(0.505f * 0.505f - 0.405f * 0.405f), 1e-4f);
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 1.5f, 1.0f), 0.0f, kNear);
    // At 2 the stem is a cylinder ending in a half sphere of its radius.
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 2.0f, 0.5f), 1.0f, kNear);
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 2.0f, 0.95f), std::sqrt(0.75f), kNear);  // half a radius from the tip
    EXPECT_NEAR(E::TaperedRadius(1.0f, 10.0f, 2.0f, 1.0f), 0.0f, kNear);
}

// nTaper 2 to 3: beads a stem's radius round, as deep as nTaper - 2.
TEST(TreeEquations, ATaperPastTwoMakesBeads)
{
    // A stem 10 long of radius 0.5: beads one long, their middles at 0.5,
    // 1.5, 2.5 from the tip and their waists at 1, 2, 3.
    EXPECT_NEAR(E::TaperedRadius(0.5f, 10.0f, 3.0f, 0.95f), 0.5f, kNear);
    EXPECT_NEAR(E::TaperedRadius(0.5f, 10.0f, 3.0f, 0.85f), 0.5f, kNear);
    EXPECT_NEAR(E::TaperedRadius(0.5f, 10.0f, 3.0f, 0.8f), 0.0f, 1e-3f);
    // Half as deep: the waists are half as thin.
    EXPECT_NEAR(E::TaperedRadius(0.5f, 10.0f, 2.5f, 0.8f), 0.25f, 1e-3f);
}

// y = 1 - 8Z; flare_z = Flare * (100^y - 1) / 100 + 1
TEST(TreeEquations, TheTrunkFlaresOverItsFirstEighth)
{
    EXPECT_NEAR(E::TrunkFlare(0.8f, 0.0f), 1.792f, kNear);
    EXPECT_NEAR(E::TrunkFlare(0.8f, 1.0f / 16.0f), 1.072f, kNear);  // y 0.5: 100^0.5 = 10
    EXPECT_NEAR(E::TrunkFlare(0.8f, 0.125f), 1.0f, kNear);
    EXPECT_NEAR(E::TrunkFlare(0.8f, 0.6f), 1.0f, kNear);
    EXPECT_NEAR(E::TrunkFlare(0.0f, 0.0f), 1.0f, kNear);
}

// Each segment turns nCurve / nCurveRes; with nCurveBack, the first half
// nCurve / (nCurveRes / 2) and the second nCurveBack / (nCurveRes / 2).
TEST(TreeEquations, AStemBendsByCurveOverItsLength)
{
    float total = 0.0f;
    for (int s = 0; s < 4; ++s)
    {
        EXPECT_NEAR(E::CurveStep(40.0f, 0.0f, s, 4), 10.0f, kNear);
        total += E::CurveStep(40.0f, 0.0f, s, 4);
    }
    EXPECT_NEAR(total, 40.0f, kNear);
}

TEST(TreeEquations, CurveBackBendsTheSecondHalfTheOtherWay)
{
    float first = 0.0f;
    float second = 0.0f;
    for (int s = 0; s < 6; ++s)
    {
        (s < 3 ? first : second) += E::CurveStep(40.0f, -20.0f, s, 6);
    }
    EXPECT_NEAR(first, 40.0f, kNear);
    EXPECT_NEAR(second, -20.0f, kNear);
}

// curve_up = AttractionUp * declination * cos(orientation) / nCurveRes
TEST(TreeEquations, ATwigTurnsUpByHowFarItLeansAndHowItLies)
{
    EXPECT_NEAR(E::AttractionStep(1.0f, 0.5f * kPi, 0.0f, 4), kPi / 8.0f, kNear);  // level, its side up
    EXPECT_NEAR(E::AttractionStep(1.0f, 0.0f, 0.0f, 4), 0.0f, kNear);              // upright already
    EXPECT_NEAR(E::AttractionStep(1.0f, 0.5f * kPi, 0.5f * kPi, 4), 0.0f, kNear);  // lying on its side
    EXPECT_NEAR(E::AttractionStep(-1.0f, 0.5f * kPi, 0.0f, 4), -kPi / 8.0f, kNear);  // negative: it hangs
}

// angle_split = nSplitAngle - declination, never below 0.
TEST(TreeEquations, AForkLeansLessTheMoreItsStemLeansAlready)
{
    EXPECT_NEAR(E::SplitLean(30.0f, 0.0f), 30.0f, kNear);
    EXPECT_NEAR(E::SplitLean(30.0f, 10.0f), 20.0f, kNear);
    EXPECT_NEAR(E::SplitLean(30.0f, 40.0f), 0.0f, kNear);
}

}  // namespace
