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

#ifndef EXPORT_OPTIONS_H
#define EXPORT_OPTIONS_H

namespace IO
{
/// Which optional columns / fields an export writes. Shared by the txt and HDF5 exporters.
struct ExportOptions
{
    bool alternateHeight        = false; ///< use per-point z instead of the person height
    bool useTrackpoints         = false; ///< same effect on z as alternateHeight (stereo points)
    bool exportViewingDirection = false; ///< add viewDirX/Y/Z columns
    bool exportAngleOfView      = false; ///< add viewAngle column
    bool exportUseM             = false; ///< metres instead of centimetres (txt only)
    bool exportMarkerID         = false; ///< add markerID column
    bool exportComment          = false; ///< txt: write the comment block; HDF5: add the comment column
};
} // namespace IO

#endif // EXPORT_OPTIONS_H
