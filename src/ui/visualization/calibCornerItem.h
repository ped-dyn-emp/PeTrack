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

#ifndef CALIBCORNERITEM_H
#define CALIBCORNERITEM_H

#include <QGraphicsItem>

class Petrack;
class AutoCalib;
class CalibFilter;

/**
 * @brief Shows all corners that were used for the last intrinsic calibration
 *
 * The corners are detected in the distorted calibration images. If the intrinsic calibration is applied to the
 * current image, the corners are undistorted with the current parameters, so that they lie on the displayed image.
 */
class CalibCornerItem : public QGraphicsItem
{
public:
    CalibCornerItem(Petrack &mainWindow, const AutoCalib &autoCalib, const CalibFilter &calibFilter);

    QRectF boundingRect() const override;
    void   paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;

private:
    Petrack           &mMainWindow;
    const AutoCalib   &mAutoCalib;
    const CalibFilter &mCalibFilter;
};

#endif // CALIBCORNERITEM_H
