/*
 * PeTrack - Software for tracking pedestrians movement in videos
 * Copyright (C) 2026 Forschungszentrum Jülich GmbH, IAS-7
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "trackerReal.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <unordered_map>
#include <vector>

using Catch::Approx;
using Action = utils::HeightResolution::Action;

// detectMissingFrames flags "N frames missing before this one" when a person's
// displacement jumps to ~(N+1)x the local average.
using Displacements = std::vector<std::unordered_map<int, double>>;

TEST_CASE("detectMissingFrames: constant displacement means no missing frames", "[export][missingFrames]")
{
    // One person (id 0) moving a steady 1.0 per frame.
    Displacements d(6, std::unordered_map<int, double>{{0, 1.0}});

    const auto missing = utils::detectMissingFrames(d);

    REQUIRE(missing.empty());
}

TEST_CASE("detectMissingFrames: a 2x jump flags one missing frame", "[export][missingFrames]")
{
    // Steady 1.0, except frame 4 jumps to 2.0 -> one frame was dropped before it.
    Displacements d(6, std::unordered_map<int, double>{{0, 1.0}});
    d[4][0] = 2.0;

    const auto missing = utils::detectMissingFrames(d);

    REQUIRE(missing.size() == 1);
    REQUIRE(missing[0].mNumber == 3); // reported at frame-1
    REQUIRE(missing[0].mCount == 1);  // round(2.0) - 1
}

TEST_CASE("detectMissingFrames: a 3x jump flags two missing frames", "[export][missingFrames]")
{
    Displacements d(6, std::unordered_map<int, double>{{0, 1.0}});
    d[4][0] = 3.0;

    const auto missing = utils::detectMissingFrames(d);

    REQUIRE(missing.size() == 1);
    REQUIRE(missing[0].mNumber == 3);
    REQUIRE(missing[0].mCount == 2); // round(3.0) - 1
}

TEST_CASE("detectMissingFrames: a jump below the rounding threshold is ignored", "[export][missingFrames]")
{
    // 1.4x rounds to 1 -> not treated as a dropped frame.
    Displacements d(6, std::unordered_map<int, double>{{0, 1.0}});
    d[4][0] = 1.4;

    const auto missing = utils::detectMissingFrames(d);

    REQUIRE(missing.empty());
}

TEST_CASE("detectMissingFrames: empty per-frame maps are skipped, not counted", "[export][missingFrames]")
{
    // No tracking data at all -> nothing to detect, and no crash.
    Displacements d(6); // six empty maps

    const auto missing = utils::detectMissingFrames(d);

    REQUIRE(missing.empty());
}

TEST_CASE("detectMissingFrames: too few frames to compare yields nothing", "[export][missingFrames]")
{
    // The algorithm only starts comparing from the third frame on.
    Displacements d(2, std::unordered_map<int, double>{{0, 5.0}});

    const auto missing = utils::detectMissingFrames(d);

    REQUIRE(missing.empty());
}

// resolveAlternateHeight

TEST_CASE("resolveAlternateHeight: a real height is kept as altitude - nearestZ", "[export][altHeight]")
{
    // altitude 250, nearestZ 70 -> z = 180
    const auto res = utils::resolveAlternateHeight(
        /*nearestZ=*/70.0,
        /*extrapolated=*/0,
        /*defaultHeight=*/160.0,
        /*altitude=*/250.0,
        /*elimTp=*/false,
        /*elimTrj=*/false);

    REQUIRE(res.action == Action::Keep);
    REQUIRE(res.z == Approx(180.0));
}

TEST_CASE("resolveAlternateHeight: no height with elim. trj. drops the whole trajectory", "[export][altHeight]")
{
    const auto res = utils::resolveAlternateHeight(
        /*nearestZ=*/-1.0,
        /*extrapolated=*/0,
        /*defaultHeight=*/160.0,
        /*altitude=*/250.0,
        /*elimTp=*/false,
        /*elimTrj=*/true);

    REQUIRE(res.action == Action::DropTrajectory);
}

TEST_CASE("resolveAlternateHeight: no height without elim. trj. falls back to default height", "[export][altHeight]")
{
    const auto res = utils::resolveAlternateHeight(
        /*nearestZ=*/-1.0,
        /*extrapolated=*/0,
        /*defaultHeight=*/160.0,
        /*altitude=*/250.0,
        /*elimTp=*/false,
        /*elimTrj=*/false);

    REQUIRE(res.action == Action::Keep);
    REQUIRE(res.z == Approx(160.0));
}

TEST_CASE("resolveAlternateHeight: extrapolated height with elim. tp. skips the point", "[export][altHeight]")
{
    // extrapolated == 2 (at the end) -> skip, but do not advance the first frame
    const auto res = utils::resolveAlternateHeight(
        /*nearestZ=*/70.0,
        /*extrapolated=*/2,
        /*defaultHeight=*/160.0,
        /*altitude=*/250.0,
        /*elimTp=*/true,
        /*elimTrj=*/false);

    REQUIRE(res.action == Action::Skip);
    REQUIRE_FALSE(res.advanceFirstFrame);
}

TEST_CASE("resolveAlternateHeight: a skipped point at the start advances the first frame", "[export][altHeight]")
{
    // extrapolated == 1 (at the start) -> skip AND advance first frame
    const auto res = utils::resolveAlternateHeight(
        /*nearestZ=*/70.0,
        /*extrapolated=*/1,
        /*defaultHeight=*/160.0,
        /*altitude=*/250.0,
        /*elimTp=*/true,
        /*elimTrj=*/false);

    REQUIRE(res.action == Action::Skip);
    REQUIRE(res.advanceFirstFrame);
}

TEST_CASE("resolveAlternateHeight: extrapolated height without elim. tp. is kept", "[export][altHeight]")
{
    // elim. tp. off -> the extrapolated height is used, point kept
    const auto res = utils::resolveAlternateHeight(
        /*nearestZ=*/50.0,
        /*extrapolated=*/1,
        /*defaultHeight=*/160.0,
        /*altitude=*/250.0,
        /*elimTp=*/false,
        /*elimTrj=*/false);

    REQUIRE(res.action == Action::Keep);
    REQUIRE(res.z == Approx(200.0));
}

TEST_CASE("resolveAlternateHeight: elim. trj. wins over elim. tp. when there is no height", "[export][altHeight]")
{
    // No height at all, both options on: the trajectory is dropped (checked first),
    // not merely the point skipped.
    const auto res = utils::resolveAlternateHeight(
        /*nearestZ=*/-1.0,
        /*extrapolated=*/1,
        /*defaultHeight=*/160.0,
        /*altitude=*/250.0,
        /*elimTp=*/true,
        /*elimTrj=*/true);

    REQUIRE(res.action == Action::DropTrajectory);
}
