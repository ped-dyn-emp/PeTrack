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

#include "calibCornerItem.h"

#include "autoCalib.h"
#include "calibFilter.h"
#include "petrack.h"

#include <QPainter>
#include <opencv2/calib3d.hpp>

CalibCornerItem::CalibCornerItem(Petrack &mainWindow, const AutoCalib &autoCalib, const CalibFilter &calibFilter) :
    mMainWindow(mainWindow), mAutoCalib(autoCalib), mCalibFilter(calibFilter)
{
}

QRectF CalibCornerItem::boundingRect() const
{
    const QImage *img = mMainWindow.getImage();
    if(!img)
    {
        return {};
    }
    const int border = mMainWindow.getImageBorderSize();
    return QRectF(-border, -border, img->width(), img->height());
}

void CalibCornerItem::paint(QPainter *painter, const QStyleOptionGraphicsItem * /*option*/, QWidget * /*widget*/)
{
    const auto &corners = mAutoCalib.getUsedCorners();
    if(corners.empty())
    {
        return;
    }

    // calibration images have no border, the displayed image (and the camera matrix) does
    const auto               border = static_cast<float>(mMainWindow.getImageBorderSize());
    std::vector<cv::Point2f> points;
    points.reserve(corners.size());
    for(const auto &corner : corners)
    {
        points.emplace_back(corner.x + border, corner.y + border);
    }

    if(mCalibFilter.getEnabled())
    {
        const auto &params = mCalibFilter.getCamParams().getValue();
        cv::Mat     camera;
        params.cameraMatrix.convertTo(camera, CV_64F);
        const cv::Mat            dist = params.getModelDistortionCoeffs();
        std::vector<cv::Point2f> undistorted;
        if(params.lensModel == LensModel::Fisheye)
        {
            cv::fisheye::undistortPoints(points, undistorted, camera, dist, cv::noArray(), camera);
        }
        else
        {
            cv::undistortPoints(
                points,
                undistorted,
                camera,
                dist,
                cv::noArray(),
                camera,
                cv::TermCriteria(cv::TermCriteria::COUNT | cv::TermCriteria::EPS, 20, 1e-6));
        }
        points = std::move(undistorted);
    }

    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(Qt::black, 0.5));
    painter->setBrush(Qt::blue);
    constexpr double radius = 3.5;
    for(const auto &p : points)
    {
        // scene coordinates have their origin at the upper left corner of the image without border
        painter->drawEllipse(QPointF(p.x - border, p.y - border), radius, radius);
    }
}
