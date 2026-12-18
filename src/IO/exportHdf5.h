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

#ifndef EXPORT_HDF5_H
#define EXPORT_HDF5_H

#include "IO/exportOptions.h"     // ExportOptions
#include "tracking/trackerReal.h" // TrackPersonReal + the Hdf5 record structs

#include <H5Cpp.h>
#include <QList>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace IO
{
/// The three record arrays an HDF5 export writes.
struct Hdf5Records
{
    std::vector<TrackPointInfoHdf5>         trajectory;
    std::vector<TrackPointOptionalInfoHdf5> optional;
    std::vector<PersonalDetailsHdf5>        personalDetails;
};

/// Build the HDF5 records (always in metres). The Qt-free part of TrackerReal::exportHdf5.
/// view dir / angle are filled only when their option is on (left at 0 otherwise);
/// marker id, height and comment are always filled - whether they become columns is
/// decided by the schema in writeHdf5Datasets. Comments are owned as std::string, so
/// Hdf5Records can be copied safely (the HDF5 write borrows a char* from them).
Hdf5Records buildHdf5Records(const QList<TrackPersonReal> &data, const ExportOptions &opts);

/// Write a scalar string attribute. Moved out of TrackerReal so writeHdf5Datasets is GUI-free.
void createHdf5Attribute(H5::H5Object &obj, const std::string &name, const std::string &description);

/// Dependent-false helper so the static_assert below only fires when the else branch is actually taken.
template <typename>
inline constexpr bool unsupportedAttributeType = false;

/// Write a scalar int / float / string attribute. Any other type is a compile-time error.
template <typename T>
void createGroupHdf5Attribute(H5::H5Object &object, const std::string &name, const T &value)
{
    H5::DataSpace attrSpace(H5S_SCALAR);
    H5::Attribute attribute;

    if constexpr(std::is_same_v<T, int>)
    {
        attribute = object.createAttribute(name, H5::PredType::NATIVE_INT, attrSpace);
        attribute.write(H5::PredType::NATIVE_INT, &value);
    }
    else if constexpr(std::is_same_v<T, float>)
    {
        attribute = object.createAttribute(name, H5::PredType::NATIVE_FLOAT, attrSpace);
        attribute.write(H5::PredType::NATIVE_FLOAT, &value);
    }
    else if constexpr(std::is_same_v<T, std::string>)
    {
        H5::StrType strType(H5::PredType::C_S1, H5T_VARIABLE);
        attribute = object.createAttribute(name, strType, attrSpace);
        attribute.write(strType, value);
    }
    else
    {
        static_assert(unsupportedAttributeType<T>, "createGroupHdf5Attribute: unsupported attribute type");
    }
}

/// Write the trajectory / petrack_data / personal_details datasets into an already-open file.
/// Which optional columns exist (view dir, angle, marker id, comment) is decided here from
/// @p opts. GUI-free (no metadata that needs the main window), so it can be unit-tested by
/// writing to a temp file and reading it back.
void writeHdf5Datasets(H5::H5File &file, const Hdf5Records &records, const ExportOptions &opts, float fps);
} // namespace IO

#endif // EXPORT_HDF5_H
