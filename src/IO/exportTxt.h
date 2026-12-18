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

#ifndef EXPORT_TXT_H
#define EXPORT_TXT_H

#include "IO/exportOptions.h" // ExportOptions

#include <QList>
#include <QStringList>

class TrackPersonReal;
class QTextStream;

namespace IO
{
/**
 * @brief Write a complete PeTrack TXT export, driven entirely by @p opts: the comment block
 * (when opts.exportComment), the descriptive header lines, the column header and the data rows.
 * The GUI-free part of TrackerReal::exportTxt - callable as one unit in a test.
 *
 * @param comments one comment per person, in export order (only used when opts.exportComment)
 */
void exportTxt(
    const QList<TrackPersonReal> &data,
    const QStringList            &comments,
    QTextStream                  &out,
    const ExportOptions          &opts);

/**
 * @brief Write tracking data as PeTrack TXT (column header + rows). A building block of exportTxt.
 *
 * Columns: id frame x y z [viewDirX viewDirY viewDirZ] [viewAngle] [markerID],
 * the bracketed ones added according to @p opts. Writes straight into the QTextStream
 * (no progress dialog or qApp), so it can run in a unit test and does not buffer the
 * whole - potentially huge - file.
 */
void exportTxtData(const QList<TrackPersonReal> &data, QTextStream &out, const ExportOptions &opts);

/**
 * @brief Write the "# personal information" comment block. A building block of exportTxt.
 *
 * Each line is "#" + ID (right-aligned, width 3) + "|" + comment; a comment with
 * newlines continues on "#   |" lines.
 *
 * @param comments one comment per person, in export order (index i -> ID i+1)
 */
void exportTxtComments(const QStringList &comments, QTextStream &out);

} // namespace IO

#endif // EXPORT_TXT_H
