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

#include "autoCalib.h"

#include "logger.h"
#include "pMessageBox.h"
#include "petrack.h"

#include <QApplication>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QProgressDialog>
#include <QtConcurrent/QtConcurrentMap>
#include <algorithm>
#include <opencv2/highgui.hpp>
#include <opencv2/objdetect/charuco_detector.hpp>
#include <optional>
#include <ranges>
#include <set>

/// definieren, wenn das Schachbrett im Mainwindow und nicht separat angezeigt werden soll:
/// fuehrt nach Calibration dazu dass play des originalvideos abstuerzt, insb wenn intr apply nicht ausgewaehlt war
#define SHOW_CALIB_MAINWINDOW

namespace
{
/**
 * @brief Creates the detector for the ChArUco board described by the settings
 *
 * @param settings[in] board geometry entered by the user
 * @param parent[in] parent for the warning dialog
 * @return detector or std::nullopt (after warning the user) if the settings describe no valid board
 */
std::optional<cv::aruco::CharucoDetector>
makeCharucoDetector(const calib::CharucoBoardSettings &settings, QWidget *parent)
{
    if(settings.markerSize <= 0)
    {
        PWarning(parent, "Calibration failed", "The marker size of the ChArUco board has to be greater than zero.");
        return std::nullopt;
    }
    if(settings.markerSize >= settings.squareSize)
    {
        PWarning(
            parent,
            "Calibration failed",
            "The marker size of the ChArUco board has to be smaller than its square size.");
        return std::nullopt;
    }
    // the dictionaries selectable in the GUI
    if(settings.dictionary < cv::aruco::DICT_4X4_50 || settings.dictionary > cv::aruco::DICT_ARUCO_ORIGINAL)
    {
        PWarning(parent, "Calibration failed", "No valid ArUco dictionary is selected for the ChArUco board.");
        return std::nullopt;
    }
    const auto dictionary = cv::aruco::getPredefinedDictionary(settings.dictionary);
    // every second square contains a marker
    if(dictionary.bytesList.rows < settings.boardSize.area() / 2)
    {
        PWarning(
            parent,
            "Calibration failed",
            QString("The selected dictionary contains too few markers for a %1x%2 ChArUco board.")
                .arg(settings.boardSize.width)
                .arg(settings.boardSize.height));
        return std::nullopt;
    }
    const cv::aruco::CharucoBoard board(settings.boardSize, settings.squareSize, settings.markerSize, dictionary);

    cv::aruco::CharucoParameters charucoParams;
    charucoParams.tryRefineMarkers = true;
    cv::aruco::DetectorParameters detectorParams;
    detectorParams.cornerRefinementMethod = cv::aruco::CORNER_REFINE_SUBPIX;

    return cv::aruco::CharucoDetector(board, charucoParams, detectorParams);
}

/**
 * @brief Checks whether all board points lie on one line (in any direction, e.g. a row, column or diagonal)
 *
 * Uses the line through the first point and the point farthest away from it and tests
 * the perpendicular distance of every point to that line.
 */
bool areCollinear(const std::vector<cv::Point3f> &objectPoints)
{
    if(objectPoints.size() < 3)
    {
        return true;
    }
    const cv::Point2f origin(objectPoints.front().x, objectPoints.front().y);
    auto              toVec = [&](const cv::Point3f &p) { return cv::Point2f(p.x, p.y) - origin; };

    const auto farthest = std::ranges::max(
        objectPoints | std::views::transform(toVec), {}, [](const cv::Point2f &v) { return v.dot(v); });
    const float length = static_cast<float>(cv::norm(farthest));
    if(length == 0.f)
    {
        return true;
    }
    // perpendicular distance = |cross(dir, v)| / |dir|; tolerance relative to the extent of the points
    const float tolerance = 1e-3f * length * length;
    return std::ranges::all_of(
        objectPoints, [&](const cv::Point3f &p) { return std::abs(farthest.cross(toVec(p))) <= tolerance; });
}

/**
 * @brief Detects the (possibly only partially visible) ChArUco board
 *
 * @param detector[in] detector of the board
 * @param view[in] image to search in
 * @param corners[out] detected (already subpixel refined) inner chessboard corners
 * @param objectPoints[out] board coordinates of the detected corners (in cm)
 * @return true if the corners can be used for calibration (at least 6 and not all on one line)
 */
bool findCharucoCorners(
    const cv::aruco::CharucoDetector &detector,
    const cv::Mat                    &view,
    std::vector<cv::Point2f>         &corners,
    std::vector<cv::Point3f>         &objectPoints)
{
    std::vector<int> ids;
    detector.detectBoard(view, corners, ids);
    // cv::fisheye::calibrate fails for a view with exactly 4 points
    if(ids.size() < 6)
    {
        return false;
    }
    std::vector<cv::Point2f> imagePoints; // same as corners
    detector.getBoard().matchImagePoints(corners, ids, objectPoints, imagePoints);

    return !areCollinear(objectPoints);
}

/**
 * @brief Returns the four outermost corners of a partially detected ChArUco board
 *
 * Counterpart to AutoCalib::getOuterChessboardCorners, which needs the complete board.
 *
 * @return upLeft, upRight, downRight, downLeft
 */
std::vector<cv::Point2f>
getOuterCharucoCorners(const std::vector<cv::Point2f> &corners, const std::vector<cv::Point3f> &objectPoints)
{
    auto extremeCorner = [&](auto score)
    {
        size_t best = 0;
        for(size_t i = 1; i < corners.size(); ++i)
        {
            if(score(objectPoints[i]) > score(objectPoints[best]))
            {
                best = i;
            }
        }
        return corners[best];
    };
    return {
        extremeCorner([](const cv::Point3f &p) { return -p.x - p.y; }),
        extremeCorner([](const cv::Point3f &p) { return p.x - p.y; }),
        extremeCorner([](const cv::Point3f &p) { return p.x + p.y; }),
        extremeCorner([](const cv::Point3f &p) { return p.y - p.x; })};
}

/// board coordinates of all inner corners of a chessboard (in cm)
std::vector<cv::Point3f> getChessboardObjectPoints(cv::Size boardSize, float squareSize)
{
    std::vector<cv::Point3f> points3d;
    for(int i = 0; i < boardSize.width * boardSize.height; i++)
    {
        points3d.push_back(
            cv::Point3f(float((i / boardSize.width) * squareSize), float((i % boardSize.width) * squareSize), 0));
    }
    return points3d;
}

/// detected corners and their board coordinates of all views used for calibration
struct CalibViews
{
    std::vector<std::vector<cv::Point2f>> imagePoints;
    std::vector<std::vector<cv::Point3f>> objectPoints;

    /// every second view, starting at offset 0 or 1
    CalibViews half(size_t offset) const
    {
        CalibViews half;
        for(size_t i = offset; i < imagePoints.size(); i += 2)
        {
            half.imagePoints.push_back(imagePoints[i]);
            half.objectPoints.push_back(objectPoints[i]);
        }
        return half;
    }
};

/// result of one lens model solve (cameraMatrix is empty if the solve failed)
struct CalibResult
{
    cv::Mat   cameraMatrix;
    cv::Mat   distortionCoeffs; /// as returned by OpenCV (number of coefficients depends on the model)
    double    reprojectionError = std::numeric_limits<double>::quiet_NaN();
    cv::Vec4d stdDevs           = cv::Vec4d::all(std::numeric_limits<double>::quiet_NaN()); /// fx, fy, cx, cy
};

struct ModelResults
{
    CalibResult standard, extended, fisheye;
};

/**
 * @brief Removes views whose reprojection error is far above the median of all views
 *
 * Only meant for gross outliers (e.g. misdetected corners or motion blur): the threshold is loose, because the
 * error of a view also depends on how well the lens model fits in the image region covered by the view.
 *
 * @param perViewErrors RMS reprojection error of every view
 * @param model name of the lens model (for the log)
 */
CalibViews filterOutlierViews(const CalibViews &views, const std::vector<double> &perViewErrors, const char *model)
{
    constexpr double maxErrorToMedian = 5.;

    if(perViewErrors.size() != views.imagePoints.size())
    {
        return views;
    }
    std::vector<double> sorted = perViewErrors;
    std::ranges::nth_element(sorted, sorted.begin() + sorted.size() / 2);
    const double maxError = maxErrorToMedian * sorted[sorted.size() / 2];

    CalibViews inliers;
    for(size_t i = 0; i < perViewErrors.size(); ++i)
    {
        if(perViewErrors[i] <= maxError)
        {
            inliers.imagePoints.push_back(views.imagePoints[i]);
            inliers.objectPoints.push_back(views.objectPoints[i]);
        }
    }
    SPDLOG_INFO(
        "{} model: discarding {} of {} views as outliers (reprojection error > {:.3f} px)",
        model,
        views.imagePoints.size() - inliers.imagePoints.size(),
        views.imagePoints.size(),
        maxError);
    return inliers;
}

/**
 * @brief Calibrates the standard, the extended and the fisheye lens model on the given views
 *
 * Every model is solved twice: on all views and, starting from that solution, again without the views
 * that are outliers for this model (see filterOutlierViews).
 *
 * @param flags flags of the standard model (user settings)
 * @param fisheyeFlags flags of the fisheye model
 */
ModelResults calibrateModels(const CalibViews &views, cv::Size imgSize, int flags, int fisheyeFlags)
{
    // the default of 30 iterations is often not enough for the extended model to converge
    // (the fisheye solve keeps its default of 100 iterations, more only cost time without changing the result)
    const cv::TermCriteria criteria(cv::TermCriteria::COUNT + cv::TermCriteria::EPS, 200, DBL_EPSILON);

    // solve of the standard or extended model, starting from guess if the flags say so;
    // perViewErrors[out] RMS reprojection error of every view
    auto calibrate =
        [&](const CalibViews &calibViews, int modelFlags, const CalibResult &guess, std::vector<double> &perViewErrors)
    {
        CalibResult result;
        cv::Mat     cameraMatrix = guess.cameraMatrix.clone(), distortionCoeffs = guess.distortionCoeffs.clone();
        std::vector<cv::Mat> rvecs, tvecs;
        cv::Mat              stdDevsIntrinsics, stdDevsExtrinsics;
        try
        {
            result.reprojectionError = cv::calibrateCamera(
                calibViews.objectPoints,
                calibViews.imagePoints,
                imgSize,
                cameraMatrix,
                distortionCoeffs,
                rvecs,
                tvecs,
                stdDevsIntrinsics,
                stdDevsExtrinsics,
                perViewErrors,
                modelFlags,
                criteria);
        }
        catch(const cv::Exception &e)
        {
            SPDLOG_WARN("Calibration failed: {}", e.what());
            return result;
        }
        result.cameraMatrix     = cameraMatrix;
        result.distortionCoeffs = distortionCoeffs;
        for(int i = 0; i < 4; ++i)
        {
            result.stdDevs[i] = stdDevsIntrinsics.at<double>(i);
        }
        return result;
    };
    // the same for the fisheye model
    auto calibrateFisheye =
        [&](const CalibViews &calibViews, int modelFlags, const CalibResult &guess, std::vector<double> &perViewErrors)
    {
        CalibResult result;
        cv::Mat     cameraMatrix = guess.cameraMatrix.clone(), distortionCoeffs = guess.distortionCoeffs.clone();
        std::vector<cv::Vec3d> rvecs, tvecs;
        try
        {
            result.reprojectionError = cv::fisheye::calibrate(
                calibViews.objectPoints,
                calibViews.imagePoints,
                imgSize,
                cameraMatrix,
                distortionCoeffs,
                rvecs,
                tvecs,
                modelFlags);
        }
        catch(const cv::Exception &e)
        {
            SPDLOG_WARN("Fisheye calibration failed: {}", e.what());
            return result;
        }
        result.cameraMatrix     = cameraMatrix;
        result.distortionCoeffs = distortionCoeffs;
        // cv::fisheye::calibrate sadly does not return the errors per view, so we have to compute them manually
        perViewErrors.clear();
        for(size_t i = 0; i < rvecs.size(); ++i)
        {
            std::vector<cv::Point2f> projected;
            cv::fisheye::projectPoints(
                calibViews.objectPoints[i], projected, rvecs[i], tvecs[i], cameraMatrix, distortionCoeffs);
            perViewErrors.push_back(
                cv::norm(calibViews.imagePoints[i], projected, cv::NORM_L2) / std::sqrt(projected.size()));
        }
        return result;
    };
    // solves on all views, then again without the outlier views (falls back to the first solution on failure)
    auto calibrateWithoutOutliers = [&](const char *model, auto solve, int modelFlags, const CalibResult &guess)
    {
        std::vector<double> perViewErrors;
        const CalibResult   all = solve(views, modelFlags, guess, perViewErrors);
        if(all.cameraMatrix.empty())
        {
            return all;
        }
        const CalibViews  inliers  = filterOutlierViews(views, perViewErrors, model);
        const CalibResult filtered = solve(inliers, modelFlags | cv::CALIB_USE_INTRINSIC_GUESS, all, perViewErrors);
        return filtered.cameraMatrix.empty() ? all : filtered;
    };

    ModelResults results;
    // for fixed aspect ratio, OpenCV keeps the ratio fx/fy of the input matrix (here 1)
    results.standard = calibrateWithoutOutliers(
        "Standard", calibrate, flags, {.cameraMatrix = cv::Mat::eye(3, 3, CV_64F), .distortionCoeffs = cv::Mat()});
    // the extended model starts from the standard solution
    if(!results.standard.cameraMatrix.empty())
    {
        results.extended = calibrateWithoutOutliers(
            "Extended",
            calibrate,
            flags | cv::CALIB_RATIONAL_MODEL | cv::CALIB_THIN_PRISM_MODEL | cv::CALIB_TILTED_MODEL |
                cv::CALIB_USE_INTRINSIC_GUESS,
            results.standard);
    }
    results.fisheye = calibrateWithoutOutliers("Fisheye", calibrateFisheye, fisheyeFlags, {});
    return results;
}

/// centers of the cells of a grid over the image that contain at least one detected corner
std::vector<cv::Point2f> coveredCellCenters(const CalibViews &views, cv::Size imgSize, int gridSize = 20)
{
    std::set<std::pair<int, int>> cells;
    for(const auto &corners : views.imagePoints)
    {
        for(const auto &p : corners)
        {
            cells.emplace(
                std::clamp(static_cast<int>(p.x * gridSize / imgSize.width), 0, gridSize - 1),
                std::clamp(static_cast<int>(p.y * gridSize / imgSize.height), 0, gridSize - 1));
        }
    }
    std::vector<cv::Point2f> centers;
    for(const auto &[col, row] : cells)
    {
        centers.emplace_back(
            (col + 0.5f) * imgSize.width / static_cast<float>(gridSize),
            (row + 0.5f) * imgSize.height / static_cast<float>(gridSize));
    }
    return centers;
}

/**
 * @brief Cross-validation by model differencing (as done by mrcal and lensboy)
 *
 * Unprojects the pixels with model a and projects the viewing rays with model b. The models are aligned
 * by the rotation that best matches their rays first: their camera frames may differ by a small rotation
 * (e.g. traded against a shifted principal point) without changing the projection itself.
 *
 * @return mean distance in px between the pixels and their reprojection, NaN if a model is missing
 */
double
projectionDifference(const CalibResult &a, const CalibResult &b, bool fisheye, const std::vector<cv::Point2f> &pixels)
{
    if(a.cameraMatrix.empty() || b.cameraMatrix.empty() || pixels.empty())
    {
        return std::numeric_limits<double>::quiet_NaN();
    }
    const cv::TermCriteria criteria(cv::TermCriteria::COUNT + cv::TermCriteria::EPS, 100, 1e-10);
    auto                   toRays = [&](const CalibResult &model)
    {
        std::vector<cv::Point2f> normalized;
        if(fisheye)
        {
            cv::fisheye::undistortPoints(
                pixels, normalized, model.cameraMatrix, model.distortionCoeffs, cv::noArray(), cv::noArray(), criteria);
        }
        else
        {
            cv::undistortPoints(
                pixels, normalized, model.cameraMatrix, model.distortionCoeffs, cv::noArray(), cv::noArray(), criteria);
        }
        std::vector<cv::Vec3d> rays;
        for(const auto &p : normalized)
        {
            rays.push_back(cv::normalize(cv::Vec3d(p.x, p.y, 1.)));
        }
        return rays;
    };
    const auto raysA = toRays(a);
    const auto raysB = toRays(b);

    // rotation maximizing sum(rayB^T * R * rayA) (Kabsch algorithm)
    cv::Matx33d cov = cv::Matx33d::zeros();
    for(size_t i = 0; i < raysA.size(); ++i)
    {
        cov += raysA[i] * raysB[i].t();
    }
    cv::Matx31d w;
    cv::Matx33d u, vt;
    cv::SVD::compute(cov, w, u, vt);
    cv::Matx33d reflection     = cv::Matx33d::eye();
    reflection(2, 2)           = cv::determinant(vt.t() * u.t()) < 0 ? -1. : 1.;
    const cv::Matx33d rotation = vt.t() * reflection * u.t();

    std::vector<cv::Point3d> rotated;
    for(const auto &ray : raysA)
    {
        rotated.emplace_back(rotation * ray);
    }
    std::vector<cv::Point2d> projected;
    const cv::Vec3d          zero(0., 0., 0.);
    if(fisheye)
    {
        cv::fisheye::projectPoints(rotated, projected, zero, zero, b.cameraMatrix, b.distortionCoeffs);
    }
    else
    {
        cv::projectPoints(rotated, zero, zero, b.cameraMatrix, b.distortionCoeffs, projected);
    }
    double sum = 0;
    for(size_t i = 0; i < pixels.size(); ++i)
    {
        sum += cv::norm(projected[i] - cv::Point2d(pixels[i]));
    }
    return sum / static_cast<double>(pixels.size());
}
} // namespace

AutoCalib::AutoCalib()
{
    mMainWindow = nullptr;

    // 6x8 und 4.6cm passen zu dem Schachbrettmuster auf der Eisenplatte mit Griff
    mBoardSizeX = 6;
    mBoardSizeY = 8;    //{6, 9};  //{6, 8}; // passt zu meinem Schachbrett, was ich ausgedruckt habe
    mSquareSize = 4.6f; // 3.f; //5.25f;
}

AutoCalib::~AutoCalib() {}

void AutoCalib::setMainWindow(Petrack *mw)
{
    mMainWindow = mw;
}

bool AutoCalib::isEmptyCalibFiles()
{
    return mCalibFiles.isEmpty();
}

void AutoCalib::addCalibFile(const QString &f)
{
    mCalibFiles += f;
}

QString AutoCalib::getCalibFile(int i)
{
    if(i < mCalibFiles.size())
    {
        return mCalibFiles.at(i);
    }
    else
    {
        return QString();
    }
}

QStringList AutoCalib::getCalibFiles()
{
    return mCalibFiles;
}

void AutoCalib::setCalibFiles(const QStringList &fl)
{
    mCalibFiles = fl;
}

bool AutoCalib::openCalibFiles()
{
    if(mMainWindow)
    {
        if(!mLastDir.isEmpty())
        {
            QStringList calibFiles = QFileDialog::getOpenFileNames(
                mMainWindow,
                Petrack::tr("Open calibration sequence"),
                mLastDir,
                "All supported types (*.bmp *.dib *.jpeg *.jpg *.jpe *.png *.pbm *.pgm *.ppm *.sr *.ras *.tiff *.tif "
                "*.exr "
                "*.jp2);;All files (*.*)");

            if(!calibFiles.isEmpty())
            {
                mCalibFiles = calibFiles;
                return true;
            }
        }
    }
    return false;
}

QString AutoCalib::getCalibVideo()
{
    return mCalibVideo;
}

void AutoCalib::setCalibVideo(const QString &v)
{
    mCalibVideo = v;
}

/**
 * @brief Opens a file dialog to select a calibration video and processes it
 *
 * Prompts the user to select a video file, then analyzes it to extract suitable calibration frames.
 *
 * @return true if a video was selected and good samples were found, false otherwise
 */
bool AutoCalib::openCalibVideo()
{
    if(mMainWindow && !mLastDir.isEmpty())
    {
        QString calibVideo = QFileDialog::getOpenFileName(
            mMainWindow,
            Petrack::tr("Open calibration video"),
            QFileInfo(mLastDir).dir().path(),
            "All supported types (*.avi *.mpg *.mts *.m2ts "
            "*.m2t *.wmv *.mov *.mp4 *.mxf);;All files (*.*)");
        if(calibVideo.isEmpty())
        {
            return false;
        }
        mCalibVideo = calibVideo;
        findGoodCalibrationSamplesFromVideo(cv::Size(mBoardSizeX, mBoardSizeY));
        return !mCalibFiles.isEmpty();
    }
    return false;
}

/**
 * @brief Extracts the four outer corners of a chessboard from a set of corners
 *
 * @param corners[in] All detected chessboard corners
 * @param boardSize[in] Size of the chessboard (width x height in squares)
 * @return Vector containing the four outer corners (top-left, top-right, bottom-right, bottom-left)
 */
std::vector<cv::Point2f>
AutoCalib::getOuterChessboardCorners(const std::vector<cv::Point2f> &corners, cv::Size &boardSize)
{
    std::vector<cv::Point2f> outerCorners;
    auto                     upLeft    = corners[0];
    auto                     upRight   = corners[boardSize.width - 1];
    auto                     downRight = corners[corners.size() - 1];
    auto                     downLeft  = corners[corners.size() - boardSize.width];
    outerCorners.push_back(upLeft);
    outerCorners.push_back(upRight);
    outerCorners.push_back(downRight);
    outerCorners.push_back(downLeft);
    return outerCorners;
}

/**
 * @brief Calculates the inner area enclosed by the outer chessboard corners
 *
 * Uses the shoelace formula to compute the area based on the four outer corners.
 *
 * @param outerCorners[in] Four outer corners of the chessboard
 * @return Area enclosed by the outer corners
 */
double AutoCalib::calcInnerAreaOfChessboard(std::vector<cv::Point2f> &outerCorners)
{
    // https://mathworld.wolfram.com/Quadrilateral.html
    cv::Point2f a = outerCorners[1] - outerCorners[0]; // upRight - upLeft
    cv::Point2f b = outerCorners[2] - outerCorners[1]; // downRight - upRight
    cv::Point2f c = outerCorners[3] - outerCorners[2]; // downLeft - downRight
    cv::Point2f p = b + c;
    cv::Point2f q = a + b;
    return cv::abs(p.cross(q)) / 2;
}

/**
 * @brief Calculates the skew of the chessboard based on outer corners
 *
 * Measures the deviation from a 90-degree angle at one corner to assess skewness.
 *
 * @param outerCorners[in] Four outer corners of the chessboard
 * @return Absolute difference between the calculated angle and 90 degrees (in radians)
 */
double AutoCalib::calcSkewOfChessboard(std::vector<cv::Point2f> &outerCorners)
{
    auto upLeft    = outerCorners[0];
    auto upRight   = outerCorners[1];
    auto downRight = outerCorners[2];

    // calculate the angle between two lines and compare to 90°
    cv::Point2f ab    = upLeft - upRight;
    cv::Point2f cb    = downRight - upRight;
    double      angle = std::acos(ab.dot(cb) / (cv::norm(ab) * cv::norm(cb)));
    return cv::abs((PI / 2.) - angle);
}

/**
 * @brief Compares coverage of grid blocks between two coverage vectors
 *
 * Determines how many new grid blocks are covered in the `covered` vector compared to `totalCovered`,
 * useful for assessing the uniqueness of a sample's spatial distribution.
 *
 * @param totalCovered[in] Vector representing previously covered grid blocks
 * @param covered[in] Vector representing grid blocks covered by the current sample
 * @return Number of newly covered blocks in `covered` that were not in `totalCovered`
 */
int AutoCalib::compareCoverage(std::vector<bool> &totalCovered, std::vector<bool> &covered)
{
    // calculate how many different blocks are covered compared to the previous samples
    int amountDiff = 0;
    for(size_t i = 0; i < totalCovered.size(); i++)
    {
        if(covered[i] && !totalCovered[i])
        {
            amountDiff++;
        }
    }
    return amountDiff;
}

/**
 * @brief Merges two coverage vectors into one
 *
 * Combines the coverage information from `covered` into `totalCovered` by performing a logical OR
 * operation on corresponding elements, updating `totalCovered` in place.
 *
 * @param totalCovered[in,out] Vector of previously covered grid blocks, updated with new coverage
 * @param covered[in] Vector of grid blocks covered by the current sample
 * @return Updated `totalCovered` vector reflecting the merged coverage
 */
std::vector<bool> AutoCalib::mergeCoverages(std::vector<bool> &totalCovered, std::vector<bool> &covered)
{
    for(size_t i = 0; i < totalCovered.size(); i++)
    {
        totalCovered[i] = totalCovered[i] || covered[i];
    }
    return totalCovered;
}

/**
 * @brief Counts the number of covered blocks in a coverage vector
 *
 * Calculates the total number of grid blocks marked as covered (true) in the provided vector.
 *
 * @param covered[in] Vector representing covered grid blocks
 * @return Number of blocks marked as covered
 */
int AutoCalib::getCovered(std::vector<bool> covered)
{
    int totalCovered = 0;
    for(size_t i = 0; i < covered.size(); i++)
    {
        if(covered[i])
        {
            totalCovered++;
        }
    }
    return totalCovered;
}

/**
 * @brief Calculates coverage of chessboard corners across an image grid
 *
 * Divides the image into a grid and determines which grid cells contain chessboard corners,
 * returning a boolean vector indicating coverage per cell.
 *
 * @param corners[in] All detected chessboard corners
 * @param imageSize[in] Size of the image (width x height in pixels)
 * @param gridSize[in] Number of grid divisions along each axis (e.g., 10 for a 10x10 grid)
 * @return Vector of booleans indicating which grid cells are covered by corners
 */
std::vector<bool> AutoCalib::calcXYCoverage(std::vector<cv::Point2f> &corners, cv::Size imageSize, int gridSize)
{
    int               rectWidth  = imageSize.width / gridSize;
    int               rectHeight = imageSize.height / gridSize;
    std::vector<bool> covered(gridSize * gridSize);


    for(size_t i = 0; i < corners.size(); i++)
    {
        cv::Point2f p = corners[i];
        // calculate according block
        int colIndex = p.x / rectWidth;
        int rowIndex = p.y / rectHeight;
        int idx      = rowIndex * gridSize + colIndex;
        covered[idx] = true;
    }
    return covered;
}

/**
 * @brief Evaluates if a sample is sufficiently different from existing good samples
 *
 * Assesses whether a new sample is unique enough to be added to the set of good samples by comparing
 * its area, skew, and grid coverage against existing samples. A sample is good if it differs significantly
 * in parameters or covers new grid areas.
 *
 * @param goodSamples[in] Vector of previously accepted calibration samples
 * @param sample[in] New sample to evaluate
 * @param totalCoverage[in,out] Vector tracking total grid coverage across all good samples
 * @return true if the sample is sufficiently different and should be added, false otherwise
 */
bool AutoCalib::isGoodSample(
    std::vector<calib::Sample> &goodSamples,
    calib::Sample              &sample,
    std::vector<bool>          &totalCoverage)
{
    if(goodSamples.size() == 0)
    {
        return true;
    }
    // a sample is considered good if the parameters differ greatly enough from the existing samples
    int    totalCovered     = getCovered(totalCoverage);
    int    notCovered       = totalCoverage.size() - totalCovered;
    int    differentCovered = compareCoverage(totalCoverage, sample.coverage);
    double diffCoverage     = static_cast<double>(differentCovered) / notCovered;

    double minDifference = std::numeric_limits<double>::max();
    for(calib::Sample goodSample : goodSamples)
    {
        double difference = goodSample.getDifference(sample);
        if(difference < minDifference)
        {
            minDifference = difference;
        }
    }
    return minDifference > 0.1 || diffCoverage > 0.1;
}

/**
 * @brief Analyzes a video to find and save frames with good chessboard samples
 *
 * Processes the video frame by frame, detects chessboard corners, evaluates their quality,
 * and saves good samples as images.
 *
 * @param boardSize[in] Size of the chessboard (width x height in squares)
 */
void AutoCalib::findGoodCalibrationSamplesFromVideo(cv::Size boardSize)
{
    cv::Mat                    view, viewGray;
    bool                       found = false;
    cv::Mat                    origImg;
    cv::Size                   imgSize;
    std::vector<cv::Point2f>   corners;
    std::vector<cv::Point3f>   objectPoints; // only needed for ChArUco
    std::vector<calib::Sample> goodSamples;
    int                        stepSize = 10;
    cv::VideoCapture           video(mCalibVideo.toStdString());
    QStringList                calibFiles;
    QString                    outputDir;

    const auto charucoDetector = mUseCharuco ? makeCharucoDetector(mCharucoBoard, mMainWindow) : std::nullopt;
    if(mUseCharuco && !charucoDetector)
    {
        return;
    }

    if(!mLastDir.isEmpty())
    {
        outputDir = QFileDialog::getExistingDirectory(
            mMainWindow,
            Petrack::tr("Choose an output directory"),
            QFileInfo(mLastDir).dir().path(),
            QFileDialog::ShowDirsOnly);
    }
    else
    {
        outputDir = QFileDialog::getExistingDirectory(
            mMainWindow,
            Petrack::tr("Choose an output directory"),
            QFileInfo(mCalibVideo).dir().path(),
            QFileDialog::ShowDirsOnly);
    }

    qApp->processEvents();

    if(outputDir.isEmpty())
    {
        return;
    }
    if(!mMainWindow->getImg().empty())
    {
        origImg = mMainWindow->getImg().clone();
    }

    // the frame count is only an estimate for some containers
    const int       frameCount = static_cast<int>(video.get(cv::CAP_PROP_FRAME_COUNT));
    QProgressDialog progress("Searching for good samples...", "Abort search", 0, frameCount / stepSize, mMainWindow);
    progress.setWindowModality(Qt::WindowModal); // blocks main window
    int               gridSize = 10;
    std::vector<bool> totalCovered(gridSize * gridSize);
    imgSize = cv::Size(video.get(cv::CAP_PROP_FRAME_WIDTH), video.get(cv::CAP_PROP_FRAME_HEIGHT));
    // search for chessbord corners in every stepSize-th image
    // read the video sequentially instead of seeking: seeking is slow and, depending on codec and container,
    // not frame accurate (it may return the same keyframe several times)
    for(int i = 0; video.grab(); ++i)
    {
        if(i % stepSize != 0)
        {
            continue;
        }
        progress.setValue(std::min(i / stepSize, progress.maximum()));
        qApp->processEvents();
        if(progress.wasCanceled())
        {
            break;
        }

        // cannot decode image
        if(!video.retrieve(view) || view.empty())
        {
            break;
        }

        found = mUseCharuco ? findCharucoCorners(*charucoDetector, view, corners, objectPoints) :
                              cv::findChessboardCorners(view, boardSize, corners, cv::CALIB_CB_ADAPTIVE_THRESH);
        if(found)
        {
            calib::Sample sample;
            sample.corners = corners;
            // evaluate how good the frame is (balance between x and y distribution, varying coverage, skew)
            auto outerCorners         = mUseCharuco ? getOuterCharucoCorners(corners, objectPoints) :
                                                      getOuterChessboardCorners(corners, boardSize);
            sample.area               = calcInnerAreaOfChessboard(outerCorners) / imgSize.area();
            sample.skew               = calcSkewOfChessboard(outerCorners);
            sample.coverage           = calcXYCoverage(corners, imgSize, gridSize);
            const cv::Scalar centroid = cv::mean(corners);
            sample.center             = cv::Point2d(centroid[0] / imgSize.width, centroid[1] / imgSize.height);

            if(isGoodSample(goodSamples, sample, totalCovered))
            {
                if(!mUseCharuco) // ChArUco corners are already refined by the detector
                {
                    cv::cvtColor(view, viewGray, cv::COLOR_BGR2GRAY);
                    cv::cornerSubPix(
                        viewGray,
                        sample.corners,
                        cv::Size(11, 11),
                        cv::Size(-1, -1),
                        cv::TermCriteria(cv::TermCriteria::EPS + cv::TermCriteria::MAX_ITER, 30, 0.1));
                }
                goodSamples.push_back(sample);
                totalCovered = mergeCoverages(totalCovered, sample.coverage);

                // handle Output
                QString outputPath = QString("%1/%2.png").arg(outputDir).arg(goodSamples.size());
                cv::imwrite(outputPath.toStdString(), view);
                calibFiles.push_back(outputPath);

                if(mUseCharuco)
                {
                    cv::aruco::drawDetectedCornersCharuco(view, sample.corners);
                }
                else
                {
                    cv::drawChessboardCorners(view, boardSize, sample.corners, found);
                }
                progress.setLabelText(
                    QString("Searching for good samples... \n Samples found: %1").arg(goodSamples.size()));
                mMainWindow->updateImage(view);
                qApp->processEvents();
            }
        }
    }
    if(calibFiles.empty())
    {
        PCritical(
            mMainWindow,
            Petrack::tr("Petrack"),
            Petrack::tr("No good samples found in the video! Try again with a better video."));
    }
    else
    {
        mCalibFiles = calibFiles;
    }
    // reset view to animation image
    if(!origImg.empty())
    {
        mMainWindow->updateImage(origImg); // now the last view will be deleted
    }
}


/**
 * @brief Loads CalibFiles, detects Chessboard corners and calibrates with these
 *
 * This function loads the calib files specified by the user. In these images
 * chessboard corners are detected and refined (cv::sornerSubPix). If this
 * detection is successful at least in one image, the detected points are used
 * for the intrinsic calibration of the camera.
 *
 * @param quadAspectRatio whether to fix the aspect ratio
 * @param fixCenter whether to fix the center/focal point
 * @param tangDist whether to use non-zero tangential distortion
 *
 * @return new parameters or std::nullopt, if no calibration could be done
 */
std::optional<IntrinsicModelsParameters> AutoCalib::autoCalib(bool quadAspectRatio, bool fixCenter, bool tangDist)
{
    if(!mMainWindow)
    {
        return std::nullopt;
    }
    // no files are selected for calibration
    if(mCalibFiles.isEmpty())
    {
        PInformation(mMainWindow, Petrack::tr("Petrack"), Petrack::tr("At first you have to select files."));
        return std::nullopt;
    }

    const cv::Size           board_size(mBoardSizeX, mBoardSizeY);
    const float              square_size = mSquareSize;
    std::vector<cv::Point2f> corners;
    std::vector<cv::Point3f> view_object_points;
    CalibViews               views;
    cv::Mat                  view, view_gray;
    bool                     found = false;
    cv::Mat                  origImg;

    const auto charuco_detector = mUseCharuco ? makeCharucoDetector(mCharucoBoard, mMainWindow) : std::nullopt;
    if(mUseCharuco && !charuco_detector)
    {
        return std::nullopt;
    }

#ifdef SHOW_CALIB_MAINWINDOW
    if(!mMainWindow->getImg().empty())
    {
        origImg = mMainWindow->getImg().clone(); // must be cloned, because mIplImg will be deleted in updateImage
    }
#endif
    // reset view to animation image
    auto restoreView = [&]
    {
#ifdef SHOW_CALIB_MAINWINDOW
        if(!origImg.empty())
        {
            mMainWindow->updateImage(origImg); // now the last view will be deleted
        }
#endif
    };

    QProgressDialog progress(
        "Calculating intrinsic camera parameters...", "Abort calculation", 0, mCalibFiles.size(), mMainWindow);
    progress.setWindowModality(Qt::WindowModal); // blocks main window
    // since Qt 6.3 Escape only rejects the dialog without emitting canceled(), so treat it as abort as well
    const auto rejectConnection = QObject::connect(&progress, &QDialog::rejected, &progress, &QProgressDialog::cancel);

    if(mUseCharuco)
    {
        SPDLOG_INFO(
            "Search for ChArUco board ({} x {} squares) with square size: {} cm, marker size: {} cm...",
            mCharucoBoard.boardSize.width,
            mCharucoBoard.boardSize.height,
            mCharucoBoard.squareSize,
            mCharucoBoard.markerSize);
    }
    else
    {
        SPDLOG_INFO(
            "Search for chessboard pattern ({} x {}) with square size: {} cm...",
            board_size.width,
            board_size.height,
            square_size);
    }
    // search for chessbord corners in every image
    for(int i = 0; i < mCalibFiles.size(); ++i)
    {
        progress.setValue(i);
        qApp->processEvents();
        if(progress.wasCanceled())
        {
            restoreView();
            return std::nullopt;
        }


        view = cv::imread(mCalibFiles.at(i).toStdString(), cv::IMREAD_COLOR);
        // cannot load image
        if(view.empty())
        {
            progress.reset();
            PCritical(
                mMainWindow,
                Petrack::tr("Petrack"),
                Petrack::tr("Cannot load %1.\nTerminate Calibration.").arg(mCalibFiles.at(i)));
            restoreView();
            return std::nullopt;
        }

        // search for chessboard corners
        found = mUseCharuco ? findCharucoCorners(*charuco_detector, view, corners, view_object_points) :
                              findChessboardCorners(view, board_size, corners, cv::CALIB_CB_ADAPTIVE_THRESH);

        if(found)
        {
            if(!mUseCharuco) // ChArUco corners are already refined by the detector
            {
                // improve the found corners' coordinate accuracy
                cv::cvtColor(view, view_gray, cv::COLOR_BGR2GRAY);
                cv::cornerSubPix(
                    view_gray,
                    corners,
                    cv::Size(11, 11),
                    cv::Size(-1, -1),
                    cv::TermCriteria(cv::TermCriteria::EPS + cv::TermCriteria::MAX_ITER, 30, 0.1));
                view_object_points = getChessboardObjectPoints(board_size, square_size);
            }

            views.imagePoints.push_back(corners);
            views.objectPoints.push_back(view_object_points);
            if(mUseCharuco)
            {
                cv::aruco::drawDetectedCornersCharuco(view, corners);
            }
            else
            {
                drawChessboardCorners(view, board_size, corners, found);
            }

#ifndef SHOW_CALIB_MAINWINDOW
            namedWindow("img", cv::WINDOW_AUTOSIZE); // 0 wenn skalierbar sein soll
            imShow("img", view);
            // cvWaitKey( 0 ); // zahl statt null, wenn nach bestimmter zeit weitergegangen werden soll
#endif
#ifdef SHOW_CALIB_MAINWINDOW
            // show image in view to show calculation
            mMainWindow->updateImage(view);
#endif
            qApp->processEvents(); // to allow events and update sceen for viewing new image
        }
        else
        {
            SPDLOG_WARN("Calibration pattern not found in: {}", mCalibFiles.at(i));
        }
    }

    // the abort may have been requested while the last image was processed
    if(progress.wasCanceled())
    {
        restoreView();
        return std::nullopt;
    }

    if(views.imagePoints.empty())
    {
        PWarning(
            mMainWindow,
            QString("Calibration failed"),
            mUseCharuco ? QString("ChArUco board not found in calibration files.") :
                          QString("Chessboard pattern (%1x%2) not found in calibration files.")
                              .arg(board_size.width)
                              .arg(board_size.height));
        return std::nullopt;
    }
    // set flags for calibration
    int flags = 0;
    if(quadAspectRatio)
    {
        flags |= cv::CALIB_FIX_ASPECT_RATIO;
    }
    if(fixCenter)
    {
        flags |= cv::CALIB_FIX_PRINCIPAL_POINT;
    }
    if(!tangDist)
    {
        flags |= cv::CALIB_ZERO_TANGENT_DIST;
    }
    // the fisheye model has neither tangential distortion nor a fixed aspect ratio
    int fisheye_flags = cv::fisheye::CALIB_RECOMPUTE_EXTRINSIC | cv::fisheye::CALIB_FIX_SKEW;
    if(fixCenter)
    {
        fisheye_flags |= cv::fisheye::CALIB_FIX_PRINCIPAL_POINT;
    }

    QObject::disconnect(rejectConnection); // the solves cannot be aborted, see below

    // The solves report no progress and cannot be interrupted. They run in the background (all at once), while
    // a local event loop keeps the GUI responsive, so that it is not reported as hanging by the OS.
    progress.setLabelText("Calibrating lens models...");
    progress.setCancelButton(nullptr);
    progress.setRange(0, 0); // busy indicator
    const cv::Size img_size = view.size();
    // all views plus both halves for the cross-validation, which compares the projections of their models
    // (every model drops its outlier views itself, the cross-validation covers the region of all views)
    const QList<CalibViews>      viewSets{views, views.half(0), views.half(1)};
    QFutureWatcher<ModelResults> watcher;
    QEventLoop                   loop;
    QObject::connect(&watcher, &QFutureWatcher<ModelResults>::finished, &loop, &QEventLoop::quit);
    // the solves cannot be aborted, so the dialog is shown again when it is closed
    QObject::connect(&progress, &QDialog::rejected, &loop, [&progress] { progress.show(); });
    QObject::connect(&progress, &QProgressDialog::canceled, &loop, [&progress] { progress.show(); });
    watcher.setFuture(
        QtConcurrent::mapped(
            viewSets,
            [&](const CalibViews &calibViews) { return calibrateModels(calibViews, img_size, flags, fisheye_flags); }));
    loop.exec();
    const ModelResults results = watcher.future().resultAt(0);
    const ModelResults even    = watcher.future().resultAt(1);
    const ModelResults odd     = watcher.future().resultAt(2);
    const auto         pixels  = coveredCellCenters(views, img_size);

    // closes the dialog before the plausibility warnings can pop up
    progress.reset();
    restoreView();

    // on failure the default parameters (with invalid reprojection error) are kept
    auto toParams = [&](const char           *name,
                        const CalibResult    &result,
                        const CalibResult    &evenResult,
                        const CalibResult    &oddResult,
                        IntrinsicCameraParams params)
    {
        if(result.cameraMatrix.empty())
        {
            return params;
        }
        const bool fisheye          = params.lensModel == LensModel::Fisheye;
        params.reprojectionError    = result.reprojectionError;
        params.stdDevs              = result.stdDevs;
        params.crossValidationError = projectionDifference(evenResult, oddResult, fisheye, pixels);
        SPDLOG_INFO(
            "{} model: reprojection error {:.3f} px, cross-validation error {:.3f} px, "
            "std. dev. fx {:.2f} fy {:.2f} cx {:.2f} cy {:.2f} px",
            name,
            params.reprojectionError,
            params.crossValidationError,
            params.stdDevs[0],
            params.stdDevs[1],
            params.stdDevs[2],
            params.stdDevs[3]);
        SPDLOG_INFO("camera matrix:\n{}", result.cameraMatrix);
        SPDLOG_INFO("distortion coefficients: {}", result.distortionCoeffs.reshape(1, 1));

        params.cameraMatrix = result.cameraMatrix.clone();
        params.cameraMatrix.at<double>(0, 2) += mMainWindow->getImageBorderSize();
        params.cameraMatrix.at<double>(1, 2) += mMainWindow->getImageBorderSize();
        // the models return different numbers of coefficients, the remaining ones stay 0
        cv::Mat coeffs = params.distortionCoeffs.colRange(0, static_cast<int>(result.distortionCoeffs.total()));
        result.distortionCoeffs.reshape(1, 1).convertTo(coeffs, CV_32F);
        checkParamPlausibility(params);
        return params;
    };

    IntrinsicModelsParameters params;
    params.oldModelParams     = toParams("Standard", results.standard, even.standard, odd.standard, {});
    params.extModelParams     = toParams("Extended", results.extended, even.extended, odd.extended, {});
    params.fisheyeModelParams = toParams("Fisheye", results.fisheye, even.fisheye, odd.fisheye, defaultFisheyeParams());

    mUsedCorners.clear();
    for(const auto &viewCorners : views.imagePoints)
    {
        mUsedCorners.insert(mUsedCorners.end(), viewCorners.begin(), viewCorners.end());
    }

    return params;
}

void AutoCalib::checkParamPlausibility(IntrinsicCameraParams &modelParams)
{
    // check camera params
    auto camParams = modelParams.cameraMatrix;
    if(camParams.at<double>(0, 0) < 0 || camParams.at<double>(0, 0) > 5000)
    {
        PWarning(
            nullptr,
            "Warning!",
            QString("Value %1 for fx might indicate poor calibration results.").arg(camParams.at<double>(0, 0)));
    }
    if(camParams.at<double>(1, 1) < 0 || camParams.at<double>(1, 1) > 5000)
    {
        PWarning(
            nullptr,
            "Warning!",
            QString("Value %1 for fy might indicate poor calibration results.").arg(camParams.at<double>(1, 1)));
    }
    if(camParams.at<double>(0, 2) < 0 || camParams.at<double>(0, 2) > 5000)
    {
        PWarning(
            nullptr,
            "Warning!",
            QString("Value %1 for cx might indicate poor calibration results.").arg(camParams.at<double>(0, 2)));
    }
    if(camParams.at<double>(1, 2) < 0 || camParams.at<double>(1, 2) > 5000)
    {
        PWarning(
            nullptr,
            "Warning!",
            QString("Value %1 for cy might indicate poor calibration results.").arg(camParams.at<double>(1, 2)));
    }
    // check distortion params
    const std::vector<std::string> distParamsNames =
        modelParams.lensModel == LensModel::Fisheye ?
            std::vector<std::string>{"k1", "k2", "k3", "k4"} :
            std::vector<std::string>{
                "r2", "r4", "tx", "ty", "r6", "k4", "k5", "k6", "s1", "s2", "s3", "s4", "taux", "tauy"};
    const cv::Mat distParams = modelParams.getModelDistortionCoeffs();
    for(int i = 0; i < distParams.cols; ++i)
    {
        if(distParams.at<float>(i) < -5 || distParams.at<float>(i) > 5)
        {
            PWarning(
                nullptr,
                "Warning!",
                QString("Value %1 for %2 might indicate poor calibration results.")
                    .arg(distParams.at<float>(i))
                    .arg(QString::fromStdString(distParamsNames[i])));
        }
    }
}
