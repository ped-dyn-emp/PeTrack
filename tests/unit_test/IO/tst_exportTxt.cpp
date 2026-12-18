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
#include <QStringList>
#include <QTextStream>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <sstream>
#include <string>
#include <vector>

using Catch::Approx;
using IO::ExportOptions;

// one person with a single track point; view dir defaults to (0,0,0), angle to -1
static TrackPersonReal makePerson(int firstFrame, double height, int markerID, const Vec3F &pt)
{
    TrackPersonReal p;
    p.init(firstFrame, height, markerID, /*comment=*/"");
    p.addEnd(pt, firstFrame);
    return p;
}

// header line + each data row split into tokens
struct Parsed
{
    std::string                           header;
    std::vector<std::vector<std::string>> rows;
};

static Parsed parse(const std::string &output)
{
    Parsed             result;
    std::istringstream iss(output);
    std::string        line;
    while(std::getline(iss, line))
    {
        if(line.empty())
        {
            continue;
        }
        if(line[0] == '#')
        {
            result.header = line;
            continue;
        }
        std::istringstream       ls(line);
        std::vector<std::string> toks;
        std::string              t;
        while(ls >> t)
        {
            toks.push_back(t);
        }
        result.rows.push_back(toks);
    }
    return result;
}

static double asNum(const std::string &s)
{
    return QString::fromStdString(s).toDouble();
}

// exportTxtData now writes straight into a QTextStream; collect it into a string for the checks
static std::string runData(const QList<TrackPersonReal> &data, const ExportOptions &opts)
{
    QString     text;
    QTextStream out(&text);
    IO::exportTxtData(data, out, opts);
    out.flush();
    return text.toStdString();
}

// header

TEST_CASE("exportTxtData: default header is exactly the 5 cm columns", "[export][txt]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, -1, Vec3F(1, 2, 3)));

    const std::string out = runData(data, ExportOptions{});

    // exact string also pins the column order
    REQUIRE(parse(out).header == "# id frame x/cm y/cm z/cm");
}

TEST_CASE("exportTxtData: use-meter header switches cm to m", "[export][txt]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, -1, Vec3F(1, 2, 3)));

    ExportOptions opts;
    opts.exportUseM = true;

    const std::string out = runData(data, opts);

    REQUIRE(parse(out).header == "# id frame x/m y/m z/m");
}

TEST_CASE("exportTxtData: all-options header has every column in the right order", "[export][txt]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, 7, Vec3F(1, 2, 3)));

    ExportOptions opts;
    opts.exportViewingDirection = true;
    opts.exportAngleOfView      = true;
    opts.exportMarkerID         = true;

    const std::string out = runData(data, opts);

    REQUIRE(parse(out).header == "# id frame x/cm y/cm z/cm viewDirX viewDirY viewDirZ viewAngle markerID");
}

// z source

TEST_CASE("exportTxtData: default z is the constant person height, not the point z", "[export][txt]")
{
    // height 180, point z 99 -> must write 180
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 180.0, -1, Vec3F(10, 20, 99)));

    const std::string out = runData(data, ExportOptions{});

    auto p = parse(out);
    REQUIRE(p.rows.size() == 1);
    REQUIRE(asNum(p.rows[0][4]) == Approx(180.0));
}

TEST_CASE("exportTxtData: alternateHeight writes the per-point z", "[export][txt]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 180.0, -1, Vec3F(10, 20, 99)));

    ExportOptions opts;
    opts.alternateHeight = true;

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(asNum(p.rows[0][4]) == Approx(99.0));
}

TEST_CASE("exportTxtData: useTrackpoints also writes the per-point z", "[export][txt]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 180.0, -1, Vec3F(10, 20, 55)));

    ExportOptions opts;
    opts.useTrackpoints = true;

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(asNum(p.rows[0][4]) == Approx(55.0));
}

// unit scaling

TEST_CASE("exportTxtData: use-meter scales x, y AND z by 1/100", "[export][txt]")
{
    // catches scaling only some of the coordinate columns
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 170.0, -1, Vec3F(100, 250, 170)));

    ExportOptions opts;
    opts.exportUseM      = true;
    opts.alternateHeight = true; // z from the point, so it gets scaled too

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(asNum(p.rows[0][2]) == Approx(1.0));
    REQUIRE(asNum(p.rows[0][3]) == Approx(2.5));
    REQUIRE(asNum(p.rows[0][4]) == Approx(1.7));
}

TEST_CASE("exportTxtData: centimetre output leaves coordinates unscaled", "[export][txt]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 170.0, -1, Vec3F(100, 250, 170)));

    ExportOptions opts;
    opts.alternateHeight = true;

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(asNum(p.rows[0][2]) == Approx(100.0));
    REQUIRE(asNum(p.rows[0][3]) == Approx(250.0));
    REQUIRE(asNum(p.rows[0][4]) == Approx(170.0));
}

// viewing direction

TEST_CASE("exportTxtData: viewing direction writes three bare numeric columns", "[export][txt]")
{
    // guards against the Vec3F ostream overload that would print "(x, y, z)"
    TrackPersonReal person = makePerson(0, 175.0, -1, Vec3F(0, 0, 0));
    person[0].setViewDirection(Vec3F(0.6, 0.8, 0.0));

    QList<TrackPersonReal> data;
    data.append(person);

    ExportOptions opts;
    opts.exportViewingDirection = true;

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(p.rows[0].size() == 8); // 5 base + 3 view dir
    REQUIRE(asNum(p.rows[0][5]) == Approx(0.6));
    REQUIRE(asNum(p.rows[0][6]) == Approx(0.8));
    REQUIRE(asNum(p.rows[0][7]) == Approx(0.0));
    for(const auto &tok : p.rows[0])
    {
        REQUIRE(tok.find('(') == std::string::npos);
    }
}

TEST_CASE("exportTxtData: a missing viewing direction serialises as 0 0 0", "[export][txt]")
{
    // #658: (0,0,0) is the "no direction computed" sentinel; pin how it's written
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, -1, Vec3F(10, 20, 30))); // view dir left default

    ExportOptions opts;
    opts.exportViewingDirection = true;

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(p.rows[0].size() == 8);
    REQUIRE(asNum(p.rows[0][5]) == Approx(0.0));
    REQUIRE(asNum(p.rows[0][6]) == Approx(0.0));
    REQUIRE(asNum(p.rows[0][7]) == Approx(0.0));
}

// angle of view

TEST_CASE("exportTxtData: angle of view writes the point's angle", "[export][txt]")
{
    TrackPersonReal person = makePerson(0, 175.0, -1, Vec3F(0, 0, 0));
    person[0].setAngleOfView(45.0f);

    QList<TrackPersonReal> data;
    data.append(person);

    ExportOptions opts;
    opts.exportAngleOfView = true;

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(p.rows[0].size() == 6); // 5 base + angle
    REQUIRE(asNum(p.rows[0][5]) == Approx(45.0));
}

TEST_CASE("exportTxtData: a missing angle of view serialises as -1", "[export][txt]")
{
    // default angle is -1 (TrackPointReal constructor); pin how it's written
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, -1, Vec3F(0, 0, 0))); // angle left default

    ExportOptions opts;
    opts.exportAngleOfView = true;

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(asNum(p.rows[0][5]) == Approx(-1.0));
}

// marker id

TEST_CASE("exportTxtData: marker ID column writes the person's marker ID", "[export][txt]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, /*markerID=*/42, Vec3F(0, 0, 0)));

    ExportOptions opts;
    opts.exportMarkerID = true;

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(p.rows[0].size() == 6);
    REQUIRE(asNum(p.rows[0][5]) == Approx(42.0));
}

// ids, frames, per-row independence

TEST_CASE("exportTxtData: person IDs are 1-based and each row keeps its own x/y", "[export][txt]")
{
    // distinct coords per person, so a carried-over value would fail the x/y check
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 170.0, -1, Vec3F(11, 12, 0)));
    data.append(makePerson(0, 160.0, -1, Vec3F(21, 22, 0)));
    data.append(makePerson(0, 150.0, -1, Vec3F(31, 32, 0)));

    const std::string out = runData(data, ExportOptions{});

    auto p = parse(out);
    REQUIRE(p.rows.size() == 3);
    for(int i = 0; i < 3; ++i)
    {
        REQUIRE(asNum(p.rows[i][0]) == Approx(i + 1));
        REQUIRE(asNum(p.rows[i][2]) == Approx(10 * (i + 1) + 1)); // x: 11, 21, 31
        REQUIRE(asNum(p.rows[i][3]) == Approx(10 * (i + 1) + 2)); // y: 12, 22, 32
    }
}

TEST_CASE("exportTxtData: multi-frame person numbers frames from firstFrame", "[export][txt]")
{
    // distinct x per frame, the formatting-side analog of the #444 accumulation bug
    TrackPersonReal person;
    person.init(/*firstFrame=*/5, 175.0, -1, "");
    person.addEnd(Vec3F(100, 0, 0), 5);
    person.addEnd(Vec3F(200, 0, 0), 6);
    person.addEnd(Vec3F(300, 0, 0), 7);

    QList<TrackPersonReal> data;
    data.append(person);

    const std::string out = runData(data, ExportOptions{});

    auto p = parse(out);
    REQUIRE(p.rows.size() == 3);
    for(int j = 0; j < 3; ++j)
    {
        REQUIRE(asNum(p.rows[j][0]) == Approx(1));
        REQUIRE(asNum(p.rows[j][1]) == Approx(5 + j));         // frame 5,6,7
        REQUIRE(asNum(p.rows[j][2]) == Approx(100 * (j + 1))); // x 100,200,300
    }
}

// combined + edge cases

TEST_CASE("exportTxtData: all options together give 10 columns with correct values", "[export][txt]")
{
    TrackPersonReal person = makePerson(0, 175.0, /*markerID=*/7, Vec3F(100, 200, 175));
    person[0].setViewDirection(Vec3F(0.0, 1.0, 0.0));
    person[0].setAngleOfView(30.0f);

    QList<TrackPersonReal> data;
    data.append(person);

    ExportOptions opts;
    opts.alternateHeight        = true;
    opts.useTrackpoints         = true;
    opts.exportViewingDirection = true;
    opts.exportAngleOfView      = true;
    opts.exportUseM             = true;
    opts.exportMarkerID         = true;

    const std::string out = runData(data, opts);

    auto p = parse(out);
    REQUIRE(p.rows.size() == 1);
    const auto &r = p.rows[0];
    REQUIRE(r.size() == 10);
    REQUIRE(asNum(r[0]) == Approx(1));    // id
    REQUIRE(asNum(r[1]) == Approx(0));    // frame
    REQUIRE(asNum(r[2]) == Approx(1.0));  // x in m
    REQUIRE(asNum(r[3]) == Approx(2.0));  // y in m
    REQUIRE(asNum(r[4]) == Approx(1.75)); // z (point z, in m)
    REQUIRE(asNum(r[5]) == Approx(0.0));  // viewDirX
    REQUIRE(asNum(r[6]) == Approx(1.0));  // viewDirY
    REQUIRE(asNum(r[7]) == Approx(0.0));  // viewDirZ
    REQUIRE(asNum(r[8]) == Approx(30.0)); // angle
    REQUIRE(asNum(r[9]) == Approx(7));    // markerID
}

TEST_CASE("exportTxtData: empty data still writes a header and no rows", "[export][txt]")
{
    QList<TrackPersonReal> data;

    const std::string out = runData(data, ExportOptions{});

    auto p = parse(out);
    REQUIRE(p.header == "# id frame x/cm y/cm z/cm");
    REQUIRE(p.rows.empty());
}

// comment block

static std::string runComments(const QStringList &comments)
{
    QString     text;
    QTextStream out(&text);
    IO::exportTxtComments(comments, out);
    out.flush();
    return text.toStdString();
}

TEST_CASE("exportTxtComments: one comment per person, 1-based IDs", "[export][txt][comment]")
{
    const std::string expected = "# personal information:\n"
                                 "# ID| Comment\n"
                                 "#  1|first\n"
                                 "#  2|second\n";
    REQUIRE(runComments({"first", "second"}) == expected);
}

TEST_CASE("exportTxtComments: a multi-line comment keeps continuation lines aligned", "[export][txt][comment]")
{
    const std::string expected = "# personal information:\n"
                                 "# ID| Comment\n"
                                 "#  1|line one\n"
                                 "#   |line two\n"
                                 "#   |line three\n";
    REQUIRE(runComments({"line one\nline two\nline three"}) == expected);
}

TEST_CASE("exportTxtComments: an empty comment still produces its ID line", "[export][txt][comment]")
{
    const std::string expected = "# personal information:\n"
                                 "# ID| Comment\n"
                                 "#  1|\n";
    REQUIRE(runComments({""}) == expected);
}

TEST_CASE("exportTxtComments: two-digit IDs stay right-aligned in the width-3 field", "[export][txt][comment]")
{
    QStringList comments;
    for(int i = 0; i < 10; ++i)
    {
        comments.append("x");
    }

    const std::string out = runComments(comments);

    REQUIRE(out.find("#  1|x\n") != std::string::npos);
    REQUIRE(out.find("#  9|x\n") != std::string::npos);
    REQUIRE(out.find("# 10|x\n") != std::string::npos);
}

TEST_CASE("exportTxtComments: no persons writes only the two header lines", "[export][txt][comment]")
{
    const std::string expected = "# personal information:\n"
                                 "# ID| Comment\n";
    REQUIRE(runComments({}) == expected);
}

// full exportTxt (comments + data as one unit)

static std::string runTxt(const QList<TrackPersonReal> &data, const QStringList &comments, const ExportOptions &opts)
{
    QString     text;
    QTextStream out(&text);
    IO::exportTxt(data, comments, out, opts);
    out.flush();
    return text.toStdString();
}

TEST_CASE("exportTxt: exportComment=false writes no comment block", "[export][txt][comment]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, -1, Vec3F(1, 2, 3)));

    const std::string out = runTxt(data, {"ignored"}, ExportOptions{});

    REQUIRE(out.find("# personal information:") == std::string::npos);
}

TEST_CASE("exportTxt: exportComment=true writes the comment block before the data", "[export][txt][comment]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, -1, Vec3F(1, 2, 3)));

    ExportOptions opts;
    opts.exportComment = true;

    const std::string out = runTxt(data, {"hi"}, opts);

    const auto commentPos = out.find("# personal information:");
    const auto columnPos  = out.find("# id frame");
    REQUIRE(commentPos != std::string::npos);
    REQUIRE(columnPos != std::string::npos);
    REQUIRE(commentPos < columnPos); // comments precede the data
    REQUIRE(out.find("#  1|hi\n") != std::string::npos);
}