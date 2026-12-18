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

#ifndef EXPORT_TRC_H
#define EXPORT_TRC_H

#include "tracking/trackPerson.h"

#include <vector>

namespace IO
{
/// Write the whole .trc document: version line, person count, then each person.
/// The Qt-free part of Petrack::exportTracker's .trc branch. Templated on the stream so it
/// takes a QTextStream in the real export and a QString-backed stream in the unit tests.
/// trcVersion is passed in (it decides which fields each line carries) - no global Petrack::trcVersion.
template <typename Stream>
Stream &exportTrc(Stream &stream, const std::vector<TrackPerson> &persons, int trcVersion)
{
    stream << "version " << trcVersion << "\n";
    stream << persons.size() << "\n";
    for(const auto &person : persons)
    {
        TrackPerson::streamTrackPerson(stream, person, trcVersion);
        stream << "\n";
    }
    return stream;
}

} // namespace IO

#endif // EXPORT_TRC_H
