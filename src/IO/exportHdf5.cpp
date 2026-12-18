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

#include "logger.h"
#include "tracking/trackerReal.h"
#include "util/vector.h"

namespace
{
// POD view used only when writing: HDF5's variable-length string needs a char*, but
// PersonalDetailsHdf5 owns its comment as a std::string so Hdf5Records stays copy-safe.
// The comment pointer here borrows the record string's buffer, which outlives the write.
struct PersonalDetailsHdf5Write
{
    int         id;
    int         markerId;
    float       height;
    const char *comment;
};
} // namespace

namespace IO
{

Hdf5Records buildHdf5Records(const QList<TrackPersonReal> &data, const ExportOptions &opts)
{
    const float scale = .01f; // HDF5 always exports metres
    Hdf5Records records;

    for(int i = 0; i < data.size(); ++i)
    {
        const TrackPersonReal &person = data.at(i);

        for(int j = 0; j < person.size(); ++j)
        {
            const TrackPointReal &tp = person.at(j);

            TrackPointInfoHdf5 point{};
            point.id    = i + 1;
            point.frame = person.firstFrame() + j;
            point.x     = tp.x() * scale;
            point.y     = tp.y() * scale;
            if(opts.alternateHeight || opts.useTrackpoints)
            {
                point.z = static_cast<float>(tp.z() * scale);
            }
            else
            {
                point.z = person.height() * scale;
            }

            TrackPointOptionalInfoHdf5 optionalInfo{};
            optionalInfo.id    = i + 1;
            optionalInfo.frame = person.firstFrame() + j;
            if(opts.exportViewingDirection)
            {
                optionalInfo.viewDirX = tp.viewDir().x();
                optionalInfo.viewDirY = tp.viewDir().y();
                optionalInfo.viewDirZ = tp.viewDir().z();
            }
            if(opts.exportAngleOfView)
            {
                optionalInfo.viewAngle = tp.angleOfView();
            }

            records.trajectory.push_back(point);
            records.optional.push_back(optionalInfo);
        }

        // marker id, height and comment are always filled; the HDF5 schema decides
        // which of them are written as columns
        PersonalDetailsHdf5 details;
        details.id       = i + 1;
        details.markerId = person.getMarkerID();
        details.height   = person.height() * scale;

        details.comment = person.getComment().toStdString();
        records.personalDetails.push_back(details);
    }

    return records;
}

void createHdf5Attribute(H5::H5Object &obj, const std::string &name, const std::string &description)
{
    try
    {
        H5::StrType varLenStrType(H5::PredType::C_S1, H5T_VARIABLE);
        varLenStrType.setCset(H5T_CSET_UTF8);
        H5::DataSpace dataSpace(H5S_SCALAR);
        H5::Attribute attr               = obj.createAttribute(name, varLenStrType, dataSpace);
        const char   *descriptionPointer = description.c_str();
        attr.write(varLenStrType, static_cast<const void *>(&descriptionPointer));
    }
    catch(const H5::AttributeIException &e)
    {
        SPDLOG_ERROR("Failed to create/write attribute '{}': {}", name, e.getCDetailMsg());
    }
}

void writeHdf5Datasets(H5::H5File &file, const Hdf5Records &records, const ExportOptions &opts, float fps)
{
    H5::StrType varStrType(H5::PredType::C_S1, H5T_VARIABLE);
    varStrType.setCset(H5T_CSET_UTF8);

    // trajectory dataset (id, frame, x, y, z - always present)
    H5::CompType trajectoryDatatype(sizeof(TrackPointInfoHdf5));
    trajectoryDatatype.insertMember("id", HOFFSET(TrackPointInfoHdf5, id), H5::PredType::NATIVE_INT);
    trajectoryDatatype.insertMember("frame", HOFFSET(TrackPointInfoHdf5, frame), H5::PredType::NATIVE_INT);
    trajectoryDatatype.insertMember("x", HOFFSET(TrackPointInfoHdf5, x), H5::PredType::NATIVE_FLOAT);
    trajectoryDatatype.insertMember("y", HOFFSET(TrackPointInfoHdf5, y), H5::PredType::NATIVE_FLOAT);
    trajectoryDatatype.insertMember("z", HOFFSET(TrackPointInfoHdf5, z), H5::PredType::NATIVE_FLOAT);

    hsize_t       dims[1] = {records.trajectory.size()};
    H5::DataSpace dataspace(1, dims);
    H5::DataSet   dataset = file.createDataSet("trajectory", trajectoryDatatype, dataspace);

    createGroupHdf5Attribute(dataset, "fps", fps);
    createHdf5Attribute(dataset, "id", "unique identifier for pedestrian");
    createHdf5Attribute(dataset, "frame", "frame number");
    createHdf5Attribute(dataset, "x", "pedestrian x-coordinate (meter [m])");
    createHdf5Attribute(dataset, "y", "pedestrian y-coordinate (meter [m])");
    createHdf5Attribute(dataset, "z", "pedestrian z-coordinate (meter [m])");

    dataset.write(records.trajectory.data(), trajectoryDatatype);

    // optional trackpoint info dataset (view dir / angle columns depend on the options)
    H5::CompType optionalDatatype(sizeof(TrackPointOptionalInfoHdf5));
    optionalDatatype.insertMember("id", HOFFSET(TrackPointOptionalInfoHdf5, id), H5::PredType::NATIVE_INT);
    optionalDatatype.insertMember("frame", HOFFSET(TrackPointOptionalInfoHdf5, frame), H5::PredType::NATIVE_INT);
    if(opts.exportViewingDirection)
    {
        optionalDatatype.insertMember(
            "view_dir_x", HOFFSET(TrackPointOptionalInfoHdf5, viewDirX), H5::PredType::NATIVE_FLOAT);
        optionalDatatype.insertMember(
            "view_dir_y", HOFFSET(TrackPointOptionalInfoHdf5, viewDirY), H5::PredType::NATIVE_FLOAT);
        optionalDatatype.insertMember(
            "view_dir_z", HOFFSET(TrackPointOptionalInfoHdf5, viewDirZ), H5::PredType::NATIVE_FLOAT);
    }
    if(opts.exportAngleOfView)
    {
        optionalDatatype.insertMember(
            "view_angle", HOFFSET(TrackPointOptionalInfoHdf5, viewAngle), H5::PredType::NATIVE_FLOAT);
    }

    hsize_t       optionalDims[1] = {records.optional.size()};
    H5::DataSpace optionalDataspace(1, optionalDims);
    H5::DataSet   optionalDataset = file.createDataSet("petrack_data", optionalDatatype, optionalDataspace);

    createGroupHdf5Attribute(optionalDataset, "fps", fps);
    createHdf5Attribute(optionalDataset, "id", "unique identifier for pedestrian");
    createHdf5Attribute(optionalDataset, "frame", "frame number");
    if(opts.exportViewingDirection)
    {
        createHdf5Attribute(
            optionalDataset, "view_dir_x", "x component of view direction unit vector [(0, 0, 0) if not present]");
        createHdf5Attribute(
            optionalDataset, "view_dir_y", "y component of view direction unit vector [(0, 0, 0) if not present]");
        createHdf5Attribute(
            optionalDataset, "view_dir_z", "z component of view direction unit vector [(0, 0, 0) if not present]");
    }
    if(opts.exportAngleOfView)
    {
        createHdf5Attribute(
            optionalDataset,
            "view_angle",
            "angle [rad] between the line from the camera to the point and the line from the camera "
            "perpendicularly to "
            "the ground");
    }

    optionalDataset.write(records.optional.data(), optionalDatatype);

    // HDF5's variable-length string needs a char*, but the records own their comments as
    // std::string. Build a transient POD view whose comment pointers borrow those strings,
    // which outlive this write - no allocation, nothing to free, and Hdf5Records stays copy-safe.
    std::vector<PersonalDetailsHdf5Write> writeDetails;
    writeDetails.reserve(records.personalDetails.size());
    for(const auto &details : records.personalDetails)
    {
        writeDetails.push_back({details.id, details.markerId, details.height, details.comment.c_str()});
    }

    // personal details dataset (marker id / comment columns depend on the options)
    H5::CompType personalDatatype(sizeof(PersonalDetailsHdf5Write));
    personalDatatype.insertMember("id", HOFFSET(PersonalDetailsHdf5Write, id), H5::PredType::NATIVE_INT);
    if(opts.exportMarkerID)
    {
        personalDatatype.insertMember(
            "marker_id", HOFFSET(PersonalDetailsHdf5Write, markerId), H5::PredType::NATIVE_INT);
    }
    personalDatatype.insertMember("height", HOFFSET(PersonalDetailsHdf5Write, height), H5::PredType::NATIVE_FLOAT);
    if(opts.exportComment)
    {
        personalDatatype.insertMember("comment", HOFFSET(PersonalDetailsHdf5Write, comment), varStrType);
    }
    hsize_t       personalDims[1] = {writeDetails.size()};
    H5::DataSpace personalDataspace(1, personalDims);
    H5::DataSet   personalDataset = file.createDataSet("personal_details", personalDatatype, personalDataspace);

    createHdf5Attribute(personalDataset, "id", "unique identifier for pedestrian");
    if(opts.exportMarkerID)
    {
        createHdf5Attribute(personalDataset, "marker_id", "marker identifier for pedestrian");
    }
    createHdf5Attribute(personalDataset, "height", "pedestrian height (meter[m])");
    if(opts.exportComment)
    {
        createHdf5Attribute(personalDataset, "comment", "comment about pedestrian");
    }

    personalDataset.write(writeDetails.data(), personalDatatype);
}

} // namespace IO
