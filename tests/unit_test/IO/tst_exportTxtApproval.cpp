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

#include "IO/exportTxt.h"
#include "trackerReal.h"
#include "util/vector.h"

#include <QList>
#include <QString>
#include <QTextStream>
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using IO::ExportOptions;

namespace
{
// A small fixed dataset that exercises the edge cases: two persons over several frames,
// one point with a view direction + angle and one without (so the "missing" 0 0 0 / -1
// defaults are covered too), one person with a marker id and one without.
QList<TrackPersonReal> approvalData()
{
    TrackPersonReal p1;
    p1.init(/*firstFrame=*/0, /*height=*/180.0, /*markerID=*/42, "");
    p1.addEnd(Vec3F(100, 200, 50), 0);
    p1.addEnd(Vec3F(110, 210, 60), 1);
    p1[0].setViewDirection(Vec3F(0.6, 0.8, 0.0));
    p1[0].setAngleOfView(30.0f);
    // p1[1] keeps the defaults: view dir (0, 0, 0), angle -1

    TrackPersonReal p2;
    p2.init(/*firstFrame=*/5, /*height=*/170.0, /*markerID=*/-1, "");
    p2.addEnd(Vec3F(300, 400, 70), 5);
    p2[0].setViewDirection(Vec3F(1.0, 0.0, 0.0));
    p2[0].setAngleOfView(15.0f);

    QList<TrackPersonReal> data;
    data.append(p1);
    data.append(p2);
    return data;
}

// One comment per person, passed to the full exportTxt. The first is multi-line so the
// continuation-line formatting ("#   |...") is covered too.
QStringList approvalComments()
{
    return {"first person\nsecond line\nthird line", "second person"};
}

// Each named combination turns on one option (plus "default" = none and "all" = everything),
// so the approved files cover the options one at a time and all together.
ExportOptions optsFor(const std::string &name)
{
    ExportOptions o;
    if(name == "metres")
    {
        o.exportUseM = true;
    }
    else if(name == "altheight")
    {
        o.alternateHeight = true;
    }
    else if(name == "viewdir")
    {
        o.exportViewingDirection = true;
    }
    else if(name == "angle")
    {
        o.exportAngleOfView = true;
    }
    else if(name == "markerid")
    {
        o.exportMarkerID = true;
    }
    else if(name == "comment")
    {
        o.exportComment = true;
    }
    else if(name == "all")
    {
        o.exportUseM             = true;
        o.alternateHeight        = true;
        o.exportViewingDirection = true;
        o.exportAngleOfView      = true;
        o.exportMarkerID         = true;
        o.exportComment          = true;
    }
    // "default": everything stays off
    return o;
}

std::string stripCr(std::string s)
{
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

// Approval check: compare the output to the approved file. On a mismatch - or on the very
// first run, when no approved file exists yet - write a "<name>.received.txt" next to it and
// fail, so a human can look at the output and, if it is correct, rename received -> expected
// and commit it. Line endings are normalised so it behaves the same on Windows and Linux.
void checkApproval(const std::string &name, const std::string &actual)
{
    namespace fs            = std::filesystem;
    const fs::path dir      = TXT_APPROVAL_DIR;
    const fs::path expected = dir / (name + ".expected.txt");
    const fs::path received = dir / (name + ".received.txt");

    std::error_code ec;
    fs::create_directories(dir, ec);

    if(!fs::exists(expected))
    {
        std::ofstream(received, std::ios::binary) << actual;
        FAIL(
            "No approved file for '" + name + "'. Review " + received.string() +
            " and, if the output is correct, rename it to " + expected.filename().string() + " and commit it.");
        return;
    }

    std::ifstream     in(expected, std::ios::binary);
    const std::string want(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>{});

    if(stripCr(actual) != stripCr(want))
    {
        std::ofstream(received, std::ios::binary) << actual;
        FAIL(
            "TXT output for '" + name + "' changed. Compare " + received.string() + " with " + expected.string() +
            "; if the new output is correct, rename received over expected and commit.");
    }
    else
    {
        fs::remove(received, ec); // keep the folder clean once it matches
        SUCCEED();
    }
}
} // namespace

TEST_CASE("exportTxt approval: full output matches the approved file", "[export][txt][approval]")
{
    const std::string name =
        GENERATE("default", "metres", "altheight", "viewdir", "angle", "markerid", "comment", "all");

    QString     text;
    QTextStream out(&text);
    IO::exportTxt(approvalData(), approvalComments(), out, optsFor(name));
    out.flush();

    checkApproval(name, text.toStdString());
}