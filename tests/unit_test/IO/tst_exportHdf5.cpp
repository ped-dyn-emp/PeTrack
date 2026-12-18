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

#include "IO/exportHdf5.h"
#include "trackerReal.h"
#include "util/vector.h"

#include <H5Cpp.h>
#include <QList>
#include <QTemporaryDir>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <set>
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

// --- buildHdf5Records (record values, always metres) ---

TEST_CASE("buildHdf5Records: x and y are scaled to metres", "[export][hdf5]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, -1, Vec3F(100, 250, 0)));

    IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});

    REQUIRE(r.trajectory.size() == 1);
    REQUIRE(r.trajectory[0].id == 1);
    REQUIRE(r.trajectory[0].frame == 0);
    REQUIRE(r.trajectory[0].x == Approx(1.0));
    REQUIRE(r.trajectory[0].y == Approx(2.5));
}

TEST_CASE("buildHdf5Records: default z is the person height in metres", "[export][hdf5]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 180.0, -1, Vec3F(10, 20, 99)));

    IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});

    REQUIRE(r.trajectory[0].z == Approx(1.8)); // 180 cm -> 1.8 m, not the point z
}

TEST_CASE("buildHdf5Records: alternateHeight uses the point z in metres", "[export][hdf5]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 180.0, -1, Vec3F(10, 20, 99)));

    ExportOptions opts;
    opts.alternateHeight = true;

    IO::Hdf5Records r = IO::buildHdf5Records(data, opts);

    REQUIRE(r.trajectory[0].z == Approx(0.99));
}

TEST_CASE("buildHdf5Records: useTrackpoints uses the point z in metres", "[export][hdf5]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 180.0, -1, Vec3F(10, 20, 55)));

    ExportOptions opts;
    opts.useTrackpoints = true;

    IO::Hdf5Records r = IO::buildHdf5Records(data, opts);

    REQUIRE(r.trajectory[0].z == Approx(0.55));
}

TEST_CASE("buildHdf5Records: view direction is filled only when the option is on", "[export][hdf5]")
{
    TrackPersonReal person = makePerson(0, 175.0, -1, Vec3F(0, 0, 0));
    person[0].setViewDirection(Vec3F(0.6, 0.8, 0.0));
    QList<TrackPersonReal> data;
    data.append(person);

    SECTION("off -> stays 0")
    {
        IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});
        REQUIRE(r.optional[0].viewDirX == Approx(0.0));
        REQUIRE(r.optional[0].viewDirY == Approx(0.0));
        REQUIRE(r.optional[0].viewDirZ == Approx(0.0));
    }
    SECTION("on -> actual values")
    {
        ExportOptions opts;
        opts.exportViewingDirection = true;
        IO::Hdf5Records r           = IO::buildHdf5Records(data, opts);
        REQUIRE(r.optional[0].viewDirX == Approx(0.6).margin(1e-5));
        REQUIRE(r.optional[0].viewDirY == Approx(0.8).margin(1e-5));
        REQUIRE(r.optional[0].viewDirZ == Approx(0.0).margin(1e-5));
    }
}

TEST_CASE("buildHdf5Records: angle of view is 0 when off, the point's angle when on", "[export][hdf5]")
{
    TrackPersonReal person = makePerson(0, 175.0, -1, Vec3F(0, 0, 0));
    person[0].setAngleOfView(30.0f);
    QList<TrackPersonReal> data;
    data.append(person);

    SECTION("off -> 0 (note: the HDF5 default is 0, unlike the txt sentinel -1)")
    {
        IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});
        REQUIRE(r.optional[0].viewAngle == Approx(0.0));
    }
    SECTION("on -> the angle")
    {
        ExportOptions opts;
        opts.exportAngleOfView = true;
        IO::Hdf5Records r      = IO::buildHdf5Records(data, opts);
        REQUIRE(r.optional[0].viewAngle == Approx(30.0).margin(1e-4));
    }
}

TEST_CASE("buildHdf5Records: marker id and height are always filled", "[export][hdf5]")
{
    QList<TrackPersonReal> data;
    data.append(makePerson(0, 170.0, /*markerID=*/42, Vec3F(0, 0, 0)));

    // no marker-id option set: the record still carries it (the option only affects the schema)
    IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});

    REQUIRE(r.personalDetails.size() == 1);
    REQUIRE(r.personalDetails[0].id == 1);
    REQUIRE(r.personalDetails[0].markerId == 42);
    REQUIRE(r.personalDetails[0].height == Approx(1.7));
}

TEST_CASE("buildHdf5Records: the comment is always carried in the record", "[export][hdf5]")
{
    TrackPersonReal person;
    person.init(0, 175.0, -1, "hello world");
    person.addEnd(Vec3F(0, 0, 0), 0);
    QList<TrackPersonReal> data;
    data.append(person);

    IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});

    REQUIRE(r.personalDetails[0].comment == "hello world");
}

TEST_CASE("buildHdf5Records: multi-person, multi-frame counts and ids", "[export][hdf5]")
{
    TrackPersonReal a;
    a.init(5, 170.0, -1, "");
    a.addEnd(Vec3F(1, 1, 0), 5);
    a.addEnd(Vec3F(2, 2, 0), 6);

    TrackPersonReal b = makePerson(0, 160.0, -1, Vec3F(3, 3, 0));

    QList<TrackPersonReal> data;
    data.append(a);
    data.append(b);

    IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});

    REQUIRE(r.trajectory.size() == 3);      // 2 + 1 points
    REQUIRE(r.optional.size() == 3);        // one optional row per point
    REQUIRE(r.personalDetails.size() == 2); // one per person
    REQUIRE(r.trajectory[0].id == 1);
    REQUIRE(r.trajectory[0].frame == 5);
    REQUIRE(r.trajectory[1].frame == 6);
    REQUIRE(r.trajectory[2].id == 2);
}

TEST_CASE("buildHdf5Records: empty data gives empty record arrays", "[export][hdf5]")
{
    QList<TrackPersonReal> data;
    IO::Hdf5Records        r = IO::buildHdf5Records(data, ExportOptions{});
    REQUIRE(r.trajectory.empty());
    REQUIRE(r.optional.empty());
    REQUIRE(r.personalDetails.empty());
}

// --- writeHdf5Datasets (read the file back; the marker-id / comment options
//     only show up as HDF5 columns, so this is the only way to test them) ---

static std::set<std::string> columnNames(H5::H5File &file, const std::string &dataset)
{
    H5::DataSet           ds = file.openDataSet(dataset);
    H5::CompType          ct = ds.getCompType();
    std::set<std::string> names;
    for(int i = 0; i < ct.getNmembers(); ++i)
    {
        names.insert(ct.getMemberName(i));
    }
    return names;
}

static void writeToFile(const std::string &path, IO::Hdf5Records &records, const ExportOptions &opts)
{
    H5::H5File file(path, H5F_ACC_TRUNC);
    IO::writeHdf5Datasets(file, records, opts, 25.0f);
    file.close();
}

TEST_CASE("writeHdf5Datasets: marker_id column appears only with the marker-id option", "[export][hdf5]")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const std::string path = (dir.path() + "/t.h5").toStdString();

    QList<TrackPersonReal> data;
    data.append(makePerson(0, 170.0, 42, Vec3F(1, 2, 0)));

    SECTION("off -> no marker_id column")
    {
        IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});
        writeToFile(path, r, ExportOptions{});

        H5::H5File f(path, H5F_ACC_RDONLY);
        REQUIRE(columnNames(f, "personal_details").count("marker_id") == 0);
    }
    SECTION("on -> marker_id column present")
    {
        ExportOptions opts;
        opts.exportMarkerID = true;
        IO::Hdf5Records r   = IO::buildHdf5Records(data, opts);
        writeToFile(path, r, opts);

        H5::H5File f(path, H5F_ACC_RDONLY);
        REQUIRE(columnNames(f, "personal_details").count("marker_id") == 1);
    }
}

TEST_CASE("writeHdf5Datasets: comment column appears only with the comment option", "[export][hdf5]")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const std::string path = (dir.path() + "/t.h5").toStdString();

    QList<TrackPersonReal> data;
    data.append(makePerson(0, 170.0, -1, Vec3F(1, 2, 0)));

    SECTION("off -> no comment column")
    {
        IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});
        writeToFile(path, r, ExportOptions{});

        H5::H5File f(path, H5F_ACC_RDONLY);
        REQUIRE(columnNames(f, "personal_details").count("comment") == 0);
    }
    SECTION("on -> comment column present")
    {
        ExportOptions opts;
        opts.exportComment = true;
        IO::Hdf5Records r  = IO::buildHdf5Records(data, opts);
        writeToFile(path, r, opts);

        H5::H5File f(path, H5F_ACC_RDONLY);
        REQUIRE(columnNames(f, "personal_details").count("comment") == 1);
    }
}

TEST_CASE("writeHdf5Datasets: view-dir and angle columns follow their options", "[export][hdf5]")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const std::string path = (dir.path() + "/t.h5").toStdString();

    QList<TrackPersonReal> data;
    data.append(makePerson(0, 170.0, -1, Vec3F(1, 2, 0)));

    ExportOptions opts;
    opts.exportViewingDirection = true;
    opts.exportAngleOfView      = true;
    IO::Hdf5Records r           = IO::buildHdf5Records(data, opts);
    writeToFile(path, r, opts);

    H5::H5File f(path, H5F_ACC_RDONLY);
    const auto cols = columnNames(f, "petrack_data");
    REQUIRE(cols.count("view_dir_x") == 1);
    REQUIRE(cols.count("view_dir_y") == 1);
    REQUIRE(cols.count("view_dir_z") == 1);
    REQUIRE(cols.count("view_angle") == 1);
}

TEST_CASE("writeHdf5Datasets: trajectory values round-trip in metres", "[export][hdf5]")
{
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const std::string path = (dir.path() + "/t.h5").toStdString();

    QList<TrackPersonReal> data;
    data.append(makePerson(0, 175.0, -1, Vec3F(100, 250, 0)));

    IO::Hdf5Records r = IO::buildHdf5Records(data, ExportOptions{});
    writeToFile(path, r, ExportOptions{});

    struct Row
    {
        int   id;
        int   frame;
        float x;
        float y;
        float z;
    };
    H5::H5File   f(path, H5F_ACC_RDONLY);
    H5::DataSet  ds = f.openDataSet("trajectory");
    H5::CompType ct(sizeof(Row));
    ct.insertMember("id", HOFFSET(Row, id), H5::PredType::NATIVE_INT);
    ct.insertMember("frame", HOFFSET(Row, frame), H5::PredType::NATIVE_INT);
    ct.insertMember("x", HOFFSET(Row, x), H5::PredType::NATIVE_FLOAT);
    ct.insertMember("y", HOFFSET(Row, y), H5::PredType::NATIVE_FLOAT);
    ct.insertMember("z", HOFFSET(Row, z), H5::PredType::NATIVE_FLOAT);

    hsize_t dims[1] = {0};
    ds.getSpace().getSimpleExtentDims(dims);
    REQUIRE(dims[0] == 1);

    std::vector<Row> rows(dims[0]);
    ds.read(rows.data(), ct);

    REQUIRE(rows[0].id == 1);
    REQUIRE(rows[0].x == Approx(1.0));
    REQUIRE(rows[0].y == Approx(2.5));
    REQUIRE(rows[0].z == Approx(1.75)); // default z = height 175 cm -> 1.75 m
}

// --- all options on: compare every dataset VALUE (not just column names) against fixed
//     expected rows, after a real write/read round-trip ---

TEST_CASE("writeHdf5Datasets: all options on, every value round-trips", "[export][hdf5]")
{
    // Fixed dataset: two persons with known positions, view directions, angles, marker ids, comments.
    TrackPersonReal p1;
    p1.init(/*firstFrame=*/0, /*height=*/180.0, /*markerID=*/7, "alice");
    p1.addEnd(Vec3F(100, 200, 50), 0);
    p1.addEnd(Vec3F(110, 210, 60), 1);
    p1[0].setViewDirection(Vec3F(0.6, 0.8, 0.0));
    p1[0].setAngleOfView(30.0f);
    p1[1].setViewDirection(Vec3F(0.0, 1.0, 0.0));
    p1[1].setAngleOfView(45.0f);

    TrackPersonReal p2;
    p2.init(/*firstFrame=*/3, /*height=*/170.0, /*markerID=*/9, "bob");
    p2.addEnd(Vec3F(-10, 20, 40), 3);
    p2[0].setViewDirection(Vec3F(1.0, 0.0, 0.0));
    p2[0].setAngleOfView(10.0f);

    QList<TrackPersonReal> data;
    data.append(p1);
    data.append(p2);

    ExportOptions opts;
    opts.alternateHeight        = true; // z = point z instead of the person height
    opts.useTrackpoints         = true;
    opts.exportViewingDirection = true;
    opts.exportAngleOfView      = true;
    opts.exportMarkerID         = true;
    opts.exportComment          = true;

    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const std::string path = (dir.path() + "/golden.h5").toStdString();

    IO::Hdf5Records r = IO::buildHdf5Records(data, opts);
    writeToFile(path, r, opts);

    H5::H5File f(path, H5F_ACC_RDONLY);

    // trajectory: id frame x y z (metres)
    {
        struct Row
        {
            int   id;
            int   frame;
            float x;
            float y;
            float z;
        };
        H5::DataSet  ds = f.openDataSet("trajectory");
        H5::CompType ct(sizeof(Row));
        ct.insertMember("id", HOFFSET(Row, id), H5::PredType::NATIVE_INT);
        ct.insertMember("frame", HOFFSET(Row, frame), H5::PredType::NATIVE_INT);
        ct.insertMember("x", HOFFSET(Row, x), H5::PredType::NATIVE_FLOAT);
        ct.insertMember("y", HOFFSET(Row, y), H5::PredType::NATIVE_FLOAT);
        ct.insertMember("z", HOFFSET(Row, z), H5::PredType::NATIVE_FLOAT);

        hsize_t dims[1] = {0};
        ds.getSpace().getSimpleExtentDims(dims);
        REQUIRE(dims[0] == 3);
        std::vector<Row> rows(dims[0]);
        ds.read(rows.data(), ct);

        REQUIRE(rows[0].id == 1);
        REQUIRE(rows[0].frame == 0);
        REQUIRE(rows[0].x == Approx(1.0));
        REQUIRE(rows[0].y == Approx(2.0));
        REQUIRE(rows[0].z == Approx(0.5));
        REQUIRE(rows[1].id == 1);
        REQUIRE(rows[1].frame == 1);
        REQUIRE(rows[1].x == Approx(1.1));
        REQUIRE(rows[1].y == Approx(2.1));
        REQUIRE(rows[1].z == Approx(0.6));
        REQUIRE(rows[2].id == 2);
        REQUIRE(rows[2].frame == 3);
        REQUIRE(rows[2].x == Approx(-0.1));
        REQUIRE(rows[2].y == Approx(0.2));
        REQUIRE(rows[2].z == Approx(0.4));
    }

    // petrack_data: id frame view_dir_x/y/z view_angle
    {
        struct Opt
        {
            int   id;
            int   frame;
            float vdx;
            float vdy;
            float vdz;
            float angle;
        };
        H5::DataSet  ds = f.openDataSet("petrack_data");
        H5::CompType ct(sizeof(Opt));
        ct.insertMember("id", HOFFSET(Opt, id), H5::PredType::NATIVE_INT);
        ct.insertMember("frame", HOFFSET(Opt, frame), H5::PredType::NATIVE_INT);
        ct.insertMember("view_dir_x", HOFFSET(Opt, vdx), H5::PredType::NATIVE_FLOAT);
        ct.insertMember("view_dir_y", HOFFSET(Opt, vdy), H5::PredType::NATIVE_FLOAT);
        ct.insertMember("view_dir_z", HOFFSET(Opt, vdz), H5::PredType::NATIVE_FLOAT);
        ct.insertMember("view_angle", HOFFSET(Opt, angle), H5::PredType::NATIVE_FLOAT);

        hsize_t dims[1] = {0};
        ds.getSpace().getSimpleExtentDims(dims);
        REQUIRE(dims[0] == 3);
        std::vector<Opt> rows(dims[0]);
        ds.read(rows.data(), ct);

        REQUIRE(rows[0].vdx == Approx(0.6).margin(1e-5));
        REQUIRE(rows[0].vdy == Approx(0.8).margin(1e-5));
        REQUIRE(rows[0].vdz == Approx(0.0).margin(1e-5));
        REQUIRE(rows[0].angle == Approx(30.0).margin(1e-4));
        REQUIRE(rows[1].vdx == Approx(0.0).margin(1e-5));
        REQUIRE(rows[1].vdy == Approx(1.0).margin(1e-5));
        REQUIRE(rows[1].angle == Approx(45.0).margin(1e-4));
        REQUIRE(rows[2].vdx == Approx(1.0).margin(1e-5));
        REQUIRE(rows[2].vdy == Approx(0.0).margin(1e-5));
        REQUIRE(rows[2].angle == Approx(10.0).margin(1e-4));
    }

    // personal_details: id marker_id height comment
    {
        struct Pers
        {
            int   id;
            int   markerId;
            float height;
            char *comment;
        };
        H5::DataSet ds = f.openDataSet("personal_details");
        H5::StrType strType(H5::PredType::C_S1, H5T_VARIABLE);
        strType.setCset(H5T_CSET_UTF8);
        H5::CompType ct(sizeof(Pers));
        ct.insertMember("id", HOFFSET(Pers, id), H5::PredType::NATIVE_INT);
        ct.insertMember("marker_id", HOFFSET(Pers, markerId), H5::PredType::NATIVE_INT);
        ct.insertMember("height", HOFFSET(Pers, height), H5::PredType::NATIVE_FLOAT);
        ct.insertMember("comment", HOFFSET(Pers, comment), strType);

        H5::DataSpace space   = ds.getSpace();
        hsize_t       dims[1] = {0};
        space.getSimpleExtentDims(dims);
        REQUIRE(dims[0] == 2);
        std::vector<Pers> rows(dims[0]);
        ds.read(rows.data(), ct);

        REQUIRE(rows[0].id == 1);
        REQUIRE(rows[0].markerId == 7);
        REQUIRE(rows[0].height == Approx(1.8));
        REQUIRE(std::string(rows[0].comment) == "alice");
        REQUIRE(rows[1].id == 2);
        REQUIRE(rows[1].markerId == 9);
        REQUIRE(rows[1].height == Approx(1.7));
        REQUIRE(std::string(rows[1].comment) == "bob");

        // HDF5 allocated the variable-length comment strings on read; give them back
        H5::DataSet::vlenReclaim(rows.data(), ct, space);
    }
}
