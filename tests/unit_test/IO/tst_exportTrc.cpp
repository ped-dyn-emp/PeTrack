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

#include "IO/exportTrc.h"
#include "trackPerson.h"
#include "trackPoint.h"
#include "util/helper.h"
#include "util/vector.h"

#include <QString>
#include <QTextStream>
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

// A track point with every serialized field set to a distinct, known value, so the whole line
// is determined and there are no defaults to guess:
//   pixel (10,20), qual 100, stereo (1,2,3), colour point (4,5), colour (60,70,80),
//   marker id 7, view direction (8,9,10).
static TrackPoint makePoint()
{
    TrackPoint p = TrackPoint::createMultiColorTrackPoint(Vec2F(10, 20), 100, Vec2F(4, 5), QColor(60, 70, 80));
    p.setStereoMarker(StereoMarker{Vec3F(1, 2, 3)});
    p.setCodeMarker(CodeMarker{7, cv::Vec3d{8, 9, 10}});
    return p;
}

static std::string pointLine(const TrackPoint &p, int version)
{
    QString     buf;
    QTextStream s(&buf);
    TrackPoint::streamTrackPoint(s, p, version);
    s.flush();
    return buf.toStdString();
}

static std::string personBlock(const TrackPerson &tp, int version)
{
    QString     buf;
    QTextStream s(&buf);
    TrackPerson::streamTrackPerson(s, tp, version);
    s.flush();
    return buf.toStdString();
}

static TrackPerson makePerson()
{
    TrackPerson tp(/*nr=*/5, /*frame=*/10, makePoint());
    tp.setHeight(180);
    tp.setColor(QColor(11, 22, 33));
    tp.setColCount(2);
    tp.setMarkerID(7);
    tp.setComment("hello");
    tp.append(makePoint());
    return tp;
}

// first line of a multi-line block
static std::string firstLine(const std::string &block)
{
    return block.substr(0, block.find('\n'));
}

// --- point line, and how the version gates its fields -------------------------------------------

TEST_CASE("streamTrackPoint writes every field in order at version 6", "[export][trc]")
{
    REQUIRE(pointLine(makePoint(), 6) == "10 20 1 2 3 100 4 5 60 70 80 7 8 9 10");
}

TEST_CASE("streamTrackPoint drops the view direction below version 6", "[export][trc]")
{
    // versions 3..5: stereo and marker id, but no view direction
    REQUIRE(pointLine(makePoint(), 5) == "10 20 1 2 3 100 4 5 60 70 80 7");
    REQUIRE(pointLine(makePoint(), 4) == "10 20 1 2 3 100 4 5 60 70 80 7");
}

TEST_CASE("streamTrackPoint drops the marker id at version 2", "[export][trc]")
{
    REQUIRE(pointLine(makePoint(), 2) == "10 20 1 2 3 100 4 5 60 70 80");
}

TEST_CASE("streamTrackPoint drops the stereo point below version 2", "[export][trc]")
{
    // oldest format: x y qual colourX colourY colour, no stereo / marker id / view direction
    REQUIRE(pointLine(makePoint(), 1) == "10 20 100 4 5 60 70 80");
}

TEST_CASE("streamTrackPoint writes -1 -1 -1 for a missing colour", "[export][trc]")
{
    // a bare point: no colour marker -> colour point (0,0), colour invalid -> -1 -1 -1
    TrackPoint bare(Vec2F(10, 20), 100);
    REQUIRE(pointLine(bare, 2) == "10 20 -1 -1 -1 100 0 0 -1 -1 -1");
}

// --- person block: header fields, marker-id gating, comment --------------------------------------

TEST_CASE("streamTrackPerson writes the header, comment and its points", "[export][trc]")
{
    const std::string expected = "5 180 10 11 2 11 22 33 7 2\n" // nr height first last colCount colour markerId size
                                 "hello\n"                      // comment
                                 "10 20 1 2 3 100 4 5 60 70 80 7 8 9 10\n"
                                 "10 20 1 2 3 100 4 5 60 70 80 7 8 9 10\n";
    REQUIRE(personBlock(makePerson(), 6) == expected);
}

TEST_CASE("streamTrackPerson writes the marker id only from version 4 on", "[export][trc]")
{
    REQUIRE(firstLine(personBlock(makePerson(), 4)) == "5 180 10 11 2 11 22 33 7 2"); // markerId present
    REQUIRE(firstLine(personBlock(makePerson(), 3)) == "5 180 10 11 2 11 22 33 2");   // markerId dropped
}

TEST_CASE("streamTrackPerson flattens a multi-line comment", "[export][trc]")
{
    TrackPerson tp = makePerson();
    tp.setComment("line a\nline b");
    const std::string block = personBlock(tp, 6);
    // the comment is the second line
    const std::string afterFirst = block.substr(block.find('\n') + 1);
    REQUIRE(firstLine(afterFirst) == "line a<br>line b");
}

// --- whole document: version line, person count, each person ------------------------------------

TEST_CASE("exportTrc writes the version line and person count", "[export][trc]")
{
    std::vector<TrackPerson> persons;
    persons.push_back(makePerson());

    const std::string expected = "version 6\n"
                                 "1\n"
                                 "5 180 10 11 2 11 22 33 7 2\n"
                                 "hello\n"
                                 "10 20 1 2 3 100 4 5 60 70 80 7 8 9 10\n"
                                 "10 20 1 2 3 100 4 5 60 70 80 7 8 9 10\n"
                                 "\n"; // blank line after each person

    QString     buf;
    QTextStream s(&buf);
    IO::exportTrc(s, persons, 6);
    s.flush();
    REQUIRE(buf.toStdString() == expected);
}

TEST_CASE("exportTrc writes the right count for several persons", "[export][trc]")
{
    std::vector<TrackPerson> persons;
    persons.push_back(makePerson());
    persons.push_back(makePerson());

    QString     buf;
    QTextStream s(&buf);
    IO::exportTrc(s, persons, 6);
    s.flush();
    const std::string out = buf.toStdString();

    // "version 6" then "2" then two person blocks
    REQUIRE(out.rfind("version 6\n2\n", 0) == 0);
    // one header line per person
    std::string::size_type n = 0;
    for(std::string::size_type p = out.find("5 180 10 11 2"); p != std::string::npos;
        p                        = out.find("5 180 10 11 2", p + 1))
    {
        ++n;
    }
    REQUIRE(n == 2);
}
