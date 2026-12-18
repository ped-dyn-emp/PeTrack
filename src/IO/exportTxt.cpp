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

#include "tracking/trackerReal.h" // TrackPersonReal, TrackPointReal
#include "util/vector.h"          // Vec3F

#include <QTextStream>

namespace IO
{

void exportTxt(
    const QList<TrackPersonReal> &data,
    const QStringList            &comments,
    QTextStream                  &out,
    const ExportOptions          &opts)
{
    if(opts.exportComment)
    {
        exportTxtComments(comments, out);
    }

    out << "# z: can be 3d position or height of person (alternating or not)\n";
    if(opts.exportViewingDirection)
    {
        out << "# viewDirX viewDirY viewDirZ: vector of direction of head of person\n";
    }
    if(opts.exportAngleOfView)
    {
        out << "# viewAngle: angle of view of camera to person from perpendicular [0..Pi/2]\n";
    }

    exportTxtData(data, out, opts);
}

void exportTxtData(const QList<TrackPersonReal> &data, QTextStream &out, const ExportOptions &opts)
{
    // coordinates are stored in cm; divide by 100 for metres.
    // float (not double) to match the original export bit-for-bit: .01f != 0.01.
    const float scale = opts.exportUseM ? .01f : 1.f;
    const char *unit  = opts.exportUseM ? "m" : "cm";

    out << "# id frame x/" << unit << " y/" << unit << " z/" << unit;
    if(opts.exportViewingDirection)
    {
        out << " viewDirX viewDirY viewDirZ";
    }
    if(opts.exportAngleOfView)
    {
        out << " viewAngle";
    }
    if(opts.exportMarkerID)
    {
        out << " markerID";
    }
    out << "\n";

    for(int i = 0; i < data.size(); ++i)
    {
        const TrackPersonReal &person = data.at(i);

        for(int j = 0; j < person.size(); ++j)
        {
            const TrackPointReal &tp = person.at(j);

            out << (i + 1) << " " << (person.firstFrame() + j) << " " << tp.x() * scale << " " << tp.y() * scale;

            if(opts.alternateHeight || opts.useTrackpoints)
            {
                out << " " << tp.z() * scale;
            }
            else
            {
                out << " " << person.height() * scale;
            }

            if(opts.exportViewingDirection)
            {
                // write the components by hand: operator<<(stream, Vec3F) prints "(x, y, z)"
                const Vec3F vd = tp.viewDir();
                out << " " << vd.x() << " " << vd.y() << " " << vd.z();
            }

            if(opts.exportAngleOfView)
            {
                out << " " << tp.angleOfView();
            }

            if(opts.exportMarkerID)
            {
                out << " " << person.getMarkerID();
            }

            out << "\n";
        }
    }
}

void exportTxtComments(const QStringList &comments, QTextStream &out)
{
    out << "# personal information:\n";
    out << "# ID| Comment\n";

    for(int i = 0; i < comments.size(); ++i)
    {
        // KeepEmptyParts so an empty comment still gets its "#  N|" line
        const QStringList lines = comments.at(i).split("\n", Qt::KeepEmptyParts);

        // qSetFieldWidth(3): ID right-aligned in a width-3 field, then reset to 0
        out << "#" << qSetFieldWidth(3) << (i + 1) << qSetFieldWidth(0) << "|" << lines.at(0) << "\n";

        for(int k = 1; k < lines.size(); ++k)
        {
            out << "#" << qSetFieldWidth(3) << " " << qSetFieldWidth(0) << "|" << lines.at(k) << "\n";
        }
    }
}

} // namespace IO