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

#ifndef AUTOCALIB_H
#define AUTOCALIB_H

#include "intrinsicCameraParams.h"

#include <QString>
#include <QStringList>
#include <opencv2/core/types.hpp>
#include <opencv2/objdetect/aruco_dictionary.hpp>
#include <optional>

class Petrack;

namespace calib
{
struct Sample
{
    std::vector<cv::Point2f> corners;
    double                   area;
    double                   skew;
    cv::Point2d              center; /// centroid of the corners, normalized to the image size ([0,1] x [0,1])
    std::vector<bool>        coverage;

    double getDifference(const Sample &other) const
    {
        double diff = 0;
        diff += cv::abs(area - other.area);
        diff += cv::abs(skew - other.skew);
        // the same board pose at a different image position is a new sample
        diff += cv::abs(center.x - other.center.x);
        diff += cv::abs(center.y - other.center.y);
        return diff;
    }
};

struct CharucoBoardSettings
{
    cv::Size                            boardSize{14, 9}; /// number of squares (x, y)
    float                               squareSize = 4.f; /// in cm
    float                               markerSize = 3.f; /// in cm
    cv::aruco::PredefinedDictionaryType dictionary = cv::aruco::DICT_5X5_100;
};
} // namespace calib


/**
 * @brief Class for intrinsic calibration
 *
 * If we know certain parameters of the camera, such as focal
 * length, radial and tangent distortion etc. we can calculate
 * where a point in the real world will be projected onto the
 * image plane and with additional information (e.g. person
 * height), the inverse is true as well. Determining these
 * parameters is called intrinsic calibration.
 *
 * This class runs the intrinsic calibration of the camera
 * based on a chessboard or ChArUco pattern, whose dimensions are
 * settable by the user. The calibration is done for the standard,
 * the extended and the fisheye lens model at once.
 */
class AutoCalib
{
public:
    AutoCalib();
    ~AutoCalib();

    void        setMainWindow(Petrack *mw);
    bool        isEmptyCalibFiles();
    void        addCalibFile(const QString &f);
    QString     getCalibFile(int i);
    QStringList getCalibFiles();
    QString     getCalibVideo();
    void        setCalibVideo(const QString &v);
    bool        openCalibVideo();
    void        setCalibFiles(const QStringList &fl);
    bool        openCalibFiles(); // return true if at least one file is selected

    inline void setBoardSizeX(int i) // 6
    {
        mBoardSizeX = i;
    }
    inline int getBoardSizeX() const // 6
    {
        return mBoardSizeX;
    }
    inline void setBoardSizeY(int i) // 8 oder 9
    {
        mBoardSizeY = i;
    }
    inline int getBoardSizeY() const // 8 oder 9
    {
        return mBoardSizeY;
    }
    inline void setSquareSize(float d) // in cm
    {
        mSquareSize = d;
    }
    inline float getSquareSize() const // in cm
    {
        return mSquareSize;
    }
    inline void    setLastDir(QString path) { mLastDir = path; }
    inline QString getLastDir() const { return mLastDir; }
    inline void    setUseCharuco(bool b) { mUseCharuco = b; }
    inline bool    getUseCharuco() const { return mUseCharuco; }
    inline void    setCharucoBoard(const calib::CharucoBoardSettings &board) { mCharucoBoard = board; }
    inline const calib::CharucoBoardSettings &getCharucoBoard() const { return mCharucoBoard; }
    /// all corners used by the last successful calibration (image coordinates without border)
    inline const std::vector<cv::Point2f> &getUsedCorners() const { return mUsedCorners; }

    virtual std::optional<IntrinsicModelsParameters> autoCalib(bool quadAspectRatio, bool fixCenter, bool tangDist);
    void                                             checkParamPlausibility(IntrinsicCameraParams &modelParams);

private:
    std::vector<cv::Point2f> getOuterChessboardCorners(const std::vector<cv::Point2f> &corners, cv::Size &boardSize);
    double                   calcInnerAreaOfChessboard(std::vector<cv::Point2f> &outerCorners);
    double                   calcSkewOfChessboard(std::vector<cv::Point2f> &outerCorners);
    int                      compareCoverage(std::vector<bool> &totalCovered, std::vector<bool> &covered);
    std::vector<bool>        mergeCoverages(std::vector<bool> &totalCovered, std::vector<bool> &covered);
    int                      getCovered(std::vector<bool> covered);
    std::vector<bool>        calcXYCoverage(std::vector<cv::Point2f> &corners, cv::Size imageSize, int gridSize);
    bool isGoodSample(std::vector<calib::Sample> &goodSamples, calib::Sample &sample, std::vector<bool> &totalCoverage);
    void findGoodCalibrationSamplesFromVideo(cv::Size boardSize);

    Petrack    *mMainWindow;
    QStringList mCalibFiles;
    QString     mCalibVideo;
    int         mBoardSizeX, mBoardSizeY;
    float       mSquareSize;
    QString     mLastDir;
    bool        mUseCharuco = true;

    calib::CharucoBoardSettings mCharucoBoard;
    std::vector<cv::Point2f>    mUsedCorners;
};

#endif
