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

#include "intrinsicBox.h"

#include "autoCalib.h"
#include "calibFilter.h"
#include "extrinsicBox.h"
#include "helper.h"
#include "importHelper.h"
#include "pGroupBox.h"
#include "pMessageBox.h"
#include "ui_intrinsicBox.h"

#include <QDomElement>
#include <QSignalBlocker>
#include <array>
#include <utility>

IntrinsicBox::IntrinsicBox(
    QWidget              *parent,
    AutoCalib            &autoCalib,
    CalibFilter          &calibFilter,
    ExtrinsicBox         &extrBox,
    std::function<void()> updateImageCallback) :
    IntrinsicBox(parent, new Ui::IntrinsicBox(), autoCalib, calibFilter, extrBox, updateImageCallback)
{
}

IntrinsicBox::IntrinsicBox(
    QWidget              *parent,
    Ui::IntrinsicBox     *ui,
    AutoCalib            &autoCalib,
    CalibFilter          &calibFilter,
    ExtrinsicBox         &extrBox,
    std::function<void()> updateImageCallback) :
    QWidget(parent),
    mUi(ui),
    mAutoCalib(autoCalib),
    mCalibFilter(calibFilter),
    mExtrBox(extrBox),
    mUpdateImageCallback(std::move(updateImageCallback))
{
    mUi->setupUi(this);
    connect(mUi->extModelCheckBox, &QCheckBox::checkStateChanged, this, &IntrinsicBox::onExtModelCheckBoxStateChanged);
    connect(mUi->extModelCheckBox, &QCheckBox::clicked, this, &IntrinsicBox::onExtModelCheckBoxClicked);
    connect(mUi->lensModel, &QComboBox::currentIndexChanged, this, &IntrinsicBox::onLensModelChanged);
    connect(mUi->quadAspectRatio, &QCheckBox::checkStateChanged, this, &IntrinsicBox::onQuadAspectRatioStateChanged);
    connect(mUi->fixCenter, &QCheckBox::checkStateChanged, this, &IntrinsicBox::onFixCenterStateChanged);
    connect(mUi->tangDist, &QCheckBox::checkStateChanged, this, &IntrinsicBox::onTangDistStateChanged);
    connect(mUi->intrActive, &QCheckBox::checkStateChanged, this, &IntrinsicBox::onIntrActiveStateChanged);
    connect(mUi->fx, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onFxValueChanged);
    connect(mUi->fy, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onFyValueChanged);
    connect(mUi->cx, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onCxValueChanged);
    connect(mUi->cy, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onCyValueChanged);
    connect(mUi->r2, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onR2ValueChanged);
    connect(mUi->r4, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onR4ValueChanged);
    connect(mUi->r6, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onR6ValueChanged);
    connect(mUi->s1, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onS1ValueChanged);
    connect(mUi->s2, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onS2ValueChanged);
    connect(mUi->s3, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onS3ValueChanged);
    connect(mUi->s4, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onS4ValueChanged);
    connect(mUi->taux, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onTauxValueChanged);
    connect(mUi->tauy, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onTauyValueChanged);
    connect(mUi->tx, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onTxValueChanged);
    connect(mUi->ty, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onTyValueChanged);
    connect(mUi->k4, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onK4ValueChanged);
    connect(mUi->k5, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onK5ValueChanged);
    connect(mUi->k6, QOverload<double>::of(&PDoubleSpinBox::valueChanged), this, &IntrinsicBox::onK6ValueChanged);
    auto connectFisheyeCoeff = [this](PDoubleSpinBox *spinBox, void (IntrinsicCameraParams::*setter)(float))
    {
        connect(
            spinBox,
            QOverload<double>::of(&PDoubleSpinBox::valueChanged),
            this,
            [this, setter](double d)
            {
                IntrinsicCameraParams params = getIntrinsicCameraParams();
                (params.*setter)(static_cast<float>(d));
                params.invalidateQuality();
                mUi->intrError->setText(QString("invalid"));

                setCurrentIntrinsicCameraParameters(params);
            });
    };
    connectFisheyeCoeff(mUi->fisheyeK1, &IntrinsicCameraParams::setFisheyeK1);
    connectFisheyeCoeff(mUi->fisheyeK2, &IntrinsicCameraParams::setFisheyeK2);
    connectFisheyeCoeff(mUi->fisheyeK3, &IntrinsicCameraParams::setFisheyeK3);
    connectFisheyeCoeff(mUi->fisheyeK4, &IntrinsicCameraParams::setFisheyeK4);
    connect(
        mUi->squareSize,
        QOverload<double>::of(&PDoubleSpinBox::valueChanged),
        this,
        &IntrinsicBox::onSquareSizeValueChanged);
    connect(
        mUi->boardSizeX, QOverload<int>::of(&QSpinBox::valueChanged), this, &IntrinsicBox::onBoardSizeXValueChanged);
    connect(
        mUi->boardSizeY, QOverload<int>::of(&QSpinBox::valueChanged), this, &IntrinsicBox::onBoardSizeYValueChanged);
    connect(mUi->calibPattern, &QComboBox::currentIndexChanged, this, &IntrinsicBox::onCalibPatternChanged);
    // both pattern settings share one grid cell; the hidden one keeps its size, so the cell always fits the
    // larger one and switching the pattern does not change the layout
    for(QWidget *properties : {mUi->chessboardProperties, mUi->charucoProperties})
    {
        QSizePolicy policy = properties->sizePolicy();
        policy.setRetainSizeWhenHidden(true);
        properties->setSizePolicy(policy);
    }
    // align the "y:" column of the chessboard settings with the wider label column of the ChArUco settings,
    // so that switching between the patterns does not move the widgets around
    mUi->ChessboardPropertiesLayout->setColumnMinimumWidth(2, mUi->charucoMarkerSizeLabel->sizeHint().width());
    onCalibPatternChanged(mUi->calibPattern->currentIndex()); // show only the settings of the initial pattern
    connect(
        mUi->charucoBoardSizeX,
        QOverload<int>::of(&QSpinBox::valueChanged),
        this,
        &IntrinsicBox::onCharucoBoardChanged);
    connect(
        mUi->charucoBoardSizeY,
        QOverload<int>::of(&QSpinBox::valueChanged),
        this,
        &IntrinsicBox::onCharucoBoardChanged);
    connect(
        mUi->charucoSquareSize,
        QOverload<double>::of(&PDoubleSpinBox::valueChanged),
        this,
        &IntrinsicBox::onCharucoBoardChanged);
    connect(
        mUi->charucoMarkerSize,
        QOverload<double>::of(&PDoubleSpinBox::valueChanged),
        this,
        &IntrinsicBox::onCharucoBoardChanged);
    connect(mUi->charucoDictionary, &QComboBox::currentIndexChanged, this, &IntrinsicBox::onCharucoBoardChanged);
    connect(mUi->calibFiles, &QPushButton::clicked, this, &IntrinsicBox::onCalibFilesClicked);
    connect(mUi->calibVideo, &QPushButton::clicked, this, &IntrinsicBox::onCalibVideoClicked);
    connect(mUi->intrCalc, &QPushButton::clicked, this, &IntrinsicBox::runAutoCalib);
    connect(
        mUi->visualizeCorners,
        &QCheckBox::toggled,
        this,
        [this](bool checked) { emit visualizeCornersChanged(checked); });
    // apply intrinsic
    mUi->intrActive->setCheckState(mCalibFilter.getEnabled() ? Qt::Checked : Qt::Unchecked);

    mModelsParams.oldModelParams = IntrinsicCameraParams{};
    mModelsParams.extModelParams = IntrinsicCameraParams{};
    updateLensModelUi();
    applyCurrentModelParamsToUi();
    setCalibSettings();
    // FocusPolicy: TabFocus and first ui-element as proxy are needed for tab order
    setFocusProxy(mUi->intrActive);
}

IntrinsicBox::~IntrinsicBox()
{
    delete mUi;
}

void IntrinsicBox::setIntrinsicCameraParams(const IntrinsicModelsParameters params)
{
    if(params == mModelsParams)
    {
        return;
    }
    mModelsParams = params;
    applyCurrentModelParamsToUi();
}

void IntrinsicBox::setCurrentIntrinsicCameraParameters(const IntrinsicCameraParams params)
{
    if(isFisheyeSelected())
    {
        mModelsParams.fisheyeModelParams = params;
    }
    else if(mUi->extModelCheckBox->isChecked())
    {
        mModelsParams.extModelParams = params;
    }
    else
    {
        mModelsParams.oldModelParams = params;
    }
    applyCurrentModelParamsToUi();
}

void IntrinsicBox::imageSizeChanged(int width, int height, int borderDiff)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();

    mCxFixed = (width - 1) / 2.;
    mCyFixed = (height - 1) / 2.;
    if(mUi->fixCenter->isChecked())
    {
        mModelsParams.oldModelParams.setCx(mCxFixed);
        mModelsParams.oldModelParams.setCy(mCyFixed);
        mModelsParams.extModelParams.setCx(mCxFixed);
        mModelsParams.extModelParams.setCy(mCyFixed);
        mModelsParams.fisheyeModelParams.setCx(mCxFixed);
        mModelsParams.fisheyeModelParams.setCy(mCyFixed);
        setValueBlocked(mUi->cx, mCxFixed);
        setValueBlocked(mUi->cy, mCyFixed);
    }
    else
    {
        try
        {
            mModelsParams.oldModelParams.setCx(mModelsParams.oldModelParams.getCx() + borderDiff);
            mModelsParams.oldModelParams.setCy(mModelsParams.oldModelParams.getCy() + borderDiff);
            mModelsParams.extModelParams.setCx(mModelsParams.extModelParams.getCx() + borderDiff);
            mModelsParams.extModelParams.setCy(mModelsParams.extModelParams.getCy() + borderDiff);
            mModelsParams.fisheyeModelParams.setCx(mModelsParams.fisheyeModelParams.getCx() + borderDiff);
            mModelsParams.fisheyeModelParams.setCy(mModelsParams.fisheyeModelParams.getCy() + borderDiff);
            setValueBlocked(mUi->cx, params.getCx() + borderDiff);
            setValueBlocked(mUi->cy, params.getCy() + borderDiff);
        }
        catch(std::domain_error &)
        {
            PCritical(
                nullptr,
                "Image resize invalidated data",
                "The image has a different size for which the current values for cx and cy are not valid anymore.");
        }
    }
    emit paramsChanged(getIntrinsicCameraParams());
}

namespace
{
/// names of the attributes of IntrinsicCameraParams::stdDevs in the project file
const std::array<QString, 4> stdDevNames{"StdDevFX", "StdDevFY", "StdDevCX", "StdDevCY"};

/// writes the quality measures of the last calibration
void setXmlQuality(QDomElement &elem, const IntrinsicCameraParams &params)
{
    elem.setAttribute("ReprError", params.getReprojectionError());
    elem.setAttribute("CrossValError", params.crossValidationError);
    for(size_t i = 0; i < stdDevNames.size(); ++i)
    {
        elem.setAttribute(stdDevNames[i], params.stdDevs[static_cast<int>(i)]);
    }
}

/// reads the quality measures of the last calibration (NaN if missing, e.g. in older projects)
void getXmlQuality(const QDomElement &elem, IntrinsicCameraParams &params)
{
    constexpr double nan        = std::numeric_limits<double>::quiet_NaN();
    params.reprojectionError    = readDouble(elem, "ReprError", nan);
    params.crossValidationError = readDouble(elem, "CrossValError", nan);
    for(size_t i = 0; i < stdDevNames.size(); ++i)
    {
        params.stdDevs[static_cast<int>(i)] = readDouble(elem, stdDevNames[i], nan);
    }
}
} // namespace

IntrinsicCameraParams IntrinsicBox::getXmlParams(const QDomElement &elem)
{
    IntrinsicCameraParams params;

    params.setFx(readDouble(elem, "FX", params.getFx()));
    params.setFy(readDouble(elem, "FY", params.getFy()));
    params.setCx(readDouble(elem, "CX", params.getCx()));
    params.setCy(readDouble(elem, "CY", params.getCy()));
    params.setR2(readDouble(elem, "R2", 0));
    params.setR4(readDouble(elem, "R4", 0));
    params.setR6(readDouble(elem, "R6", 0));
    params.setTx(readDouble(elem, "TX", 0));
    params.setTy(readDouble(elem, "TY", 0));
    params.setK4(readDouble(elem, "K4", 0));
    params.setK5(readDouble(elem, "K5", 0));
    params.setK6(readDouble(elem, "K6", 0));
    params.setS1(readDouble(elem, "S1", 0));
    params.setS2(readDouble(elem, "S2", 0));
    params.setS3(readDouble(elem, "S3", 0));
    params.setS4(readDouble(elem, "S4", 0));
    params.setTaux(readDouble(elem, "TAUX", 0));
    params.setTauy(readDouble(elem, "TAUY", 0));
    getXmlQuality(elem, params);

    return params;
}

IntrinsicCameraParams IntrinsicBox::getXmlFisheyeParams(const QDomElement &elem)
{
    // a missing element (project older than the fisheye support) gives the default parameters
    IntrinsicCameraParams params = defaultFisheyeParams();
    params.setFx(readDouble(elem, "FX", params.getFx()));
    params.setFy(readDouble(elem, "FY", params.getFy()));
    params.setCx(readDouble(elem, "CX", params.getCx()));
    params.setCy(readDouble(elem, "CY", params.getCy()));
    params.setFisheyeK1(readDouble(elem, "K1", 0));
    params.setFisheyeK2(readDouble(elem, "K2", 0));
    params.setFisheyeK3(readDouble(elem, "K3", 0));
    params.setFisheyeK4(readDouble(elem, "K4", 0));
    getXmlQuality(elem, params);

    return params;
}

void IntrinsicBox::loadCalibFiles(QDomElement &subSubElem)
{
    if(subSubElem.hasAttribute("CALIB_FILES"))
    {
        QStringList fl = (subSubElem.attribute("CALIB_FILES")).split(",");
        QString     tmpStr;
        for(int i = 0; i < fl.size(); ++i)
        {
            if((fl[i] = fl[i].trimmed()) == "")
            {
                fl.removeAt(i);
            }
            else
            {
                tmpStr = getExistingFile(fl[i]);
                if(tmpStr != "")
                {
                    fl[i] = tmpStr;
                }
            }
        }
        // auch setzen, wenn leer, vielleicht ist das ja gewuenscht
        mAutoCalib.setCalibFiles(fl);
        if(!fl.isEmpty())
        {
            mUi->intrCalc->setEnabled(true);
        }
    }
    mAutoCalib.setCalibVideo(getExistingFile(readQString(subSubElem, "CALIB_VIDEO", "")));
}

bool IntrinsicBox::getXml(QDomElement &subSubElem)
{
    if(subSubElem.tagName() == "PATTERN")
    {
        loadIntValue(subSubElem, "BOARD_SIZE_X", mUi->boardSizeX, 6);
        loadIntValue(subSubElem, "BOARD_SIZE_Y", mUi->boardSizeY, 8);
        loadDoubleValue(subSubElem, "SQUARE_SIZE", mUi->squareSize, 4.6);
        // projects without TYPE are older than the ChArUco support and use the chessboard
        loadActiveIndex(subSubElem, "TYPE", mUi->calibPattern, 0);
        loadIntValue(subSubElem, "CHARUCO_BOARD_SIZE_X", mUi->charucoBoardSizeX, 14);
        loadIntValue(subSubElem, "CHARUCO_BOARD_SIZE_Y", mUi->charucoBoardSizeY, 9);
        loadDoubleValue(subSubElem, "CHARUCO_SQUARE_SIZE", mUi->charucoSquareSize, 4.0);
        loadDoubleValue(subSubElem, "CHARUCO_MARKER_SIZE", mUi->charucoMarkerSize, 3.0);
        loadActiveIndex(subSubElem, "CHARUCO_DICTIONARY", mUi->charucoDictionary, cv::aruco::DICT_5X5_100);
    }
    else if(subSubElem.tagName() == "INTRINSIC_PARAMETERS")
    {
        loadBoolValue(subSubElem, "ENABLED", mUi->intrActive, false);
        // signals are supposed to change model values; but since we read them in
        // from a valid file, no changes are neccessary -> can safely block signals
        loadBoolValue(subSubElem, "QUAD_ASPECT_RATIO", mUi->quadAspectRatio, false);
        loadBoolValue(subSubElem, "FIX_CENTER", mUi->fixCenter, false);
        loadBoolValue(subSubElem, "TANG_DIST", mUi->tangDist, false);

        if(subSubElem.elementsByTagName("OLD_MODEL").isEmpty())
        {
            bool useNewModel = true;
            auto params      = getXmlParams(subSubElem);

            if(subSubElem.hasAttribute("EXT_MODEL_ENABLED"))
            {
                useNewModel = readBool(subSubElem, "EXT_MODEL_ENABLED");
            }
            else
            {
                useNewModel = params.getS1() != 0.;
            }

            if(useNewModel)
            {
                mModelsParams.extModelParams = params;
                mModelsParams.oldModelParams = IntrinsicCameraParams{};
            }
            else
            {
                mModelsParams.oldModelParams = params;
                mModelsParams.extModelParams = IntrinsicCameraParams{};
            }
        }
        else
        {
            // new file with multiple models saved
            mModelsParams.extModelParams = getXmlParams(subSubElem.firstChildElement("EXT_MODEL"));
            mModelsParams.oldModelParams = getXmlParams(subSubElem.firstChildElement("OLD_MODEL"));
        }
        mModelsParams.fisheyeModelParams = getXmlFisheyeParams(subSubElem.firstChildElement("FISHEYE_MODEL"));
        checkModelParams(mModelsParams.oldModelParams);
        checkModelParams(mModelsParams.extModelParams);
        checkModelParams(mModelsParams.fisheyeModelParams);

        loadBoolValue(subSubElem, "EXT_MODEL_ENABLED", mUi->extModelCheckBox, false);
        {
            // loading a project is no user change, so no question about the extrinsic calibration
            QSignalBlocker blocker(mUi->lensModel);
            // projects without LENS_MODEL are older than the fisheye support and use the standard model
            loadActiveIndex(subSubElem, "LENS_MODEL", mUi->lensModel, static_cast<int>(LensModel::BrownConrady));
        }
        updateLensModelUi();

        loadCalibFiles(subSubElem);

        const QDomElement root = subSubElem.ownerDocument().firstChildElement("PETRACK");

        if(newerThanVersion(QString("0.9.0"), root.attribute("VERSION")))
        {
            PWarning(
                this,
                tr("PeTrack"),
                tr("You are using a project version lower than 0.9: Therefore, the extended intrinsic calibration "
                   "model is disabled."));
            mUi->extModelCheckBox->setChecked(false);
            // when using the old model all extended model parameters should be set to zero
            setExtendedParametersInOldModelToZero();
        }
        else if(newerThanVersion(QString("0.9.2"), root.attribute("VERSION")))
        {
            // only checking one parameter because if the ext. model is used all parameters are not equal to zero
            if(mUi->s1->value() == 0.)
            {
                mUi->extModelCheckBox->setChecked(false);
            }
            else
            {
                mUi->extModelCheckBox->setChecked(true);
            }
        }
        if(newerThanVersion(QString("0.10.3"), root.attribute("VERSION")))
        {
            IntrinsicCameraParams standardParams{};
            if(mModelsParams.oldModelParams == standardParams || mModelsParams.extModelParams == standardParams)
            {
                PWarning(
                    this,
                    tr("PeTrack"),
                    tr("You are using a project version that only uses one calibration model. To use both, you need to "
                       "recalibrate"));
            }
        }
        applyCurrentModelParamsToUi();
        setCalibSettings();
        if(subSubElem.hasAttribute("IMMUTABLE"))
        {
            if(this->parent())
            {
                auto *parent = dynamic_cast<PGroupBox *>(this->parent()->parent());
                if(parent)
                {
                    parent->setImmutable(readBool(subSubElem, "IMMUTABLE", false));
                }
            }
        }
    }
    else
    {
        return false;
    }
    return true;
}

void IntrinsicBox::setXml(QDomElement &subElem) const
{
    auto subSubElem = (subElem.ownerDocument()).createElement("PATTERN");
    subSubElem.setAttribute("BOARD_SIZE_X", mAutoCalib.getBoardSizeX()); // 6
    subSubElem.setAttribute("BOARD_SIZE_Y", mAutoCalib.getBoardSizeY()); // 8 oder 9
    subSubElem.setAttribute("SQUARE_SIZE", mAutoCalib.getSquareSize());  // in cm
    subSubElem.setAttribute("TYPE", mAutoCalib.getUseCharuco() ? 1 : 0); // 0: chessboard, 1: ChArUco
    const auto &charucoBoard = mAutoCalib.getCharucoBoard();
    subSubElem.setAttribute("CHARUCO_BOARD_SIZE_X", charucoBoard.boardSize.width);
    subSubElem.setAttribute("CHARUCO_BOARD_SIZE_Y", charucoBoard.boardSize.height);
    subSubElem.setAttribute("CHARUCO_SQUARE_SIZE", charucoBoard.squareSize); // in cm
    subSubElem.setAttribute("CHARUCO_MARKER_SIZE", charucoBoard.markerSize); // in cm
    subSubElem.setAttribute("CHARUCO_DICTIONARY", static_cast<int>(charucoBoard.dictionary));
    subElem.appendChild(subSubElem);

    subSubElem = (subElem.ownerDocument()).createElement("INTRINSIC_PARAMETERS");
    subSubElem.setAttribute("ENABLED", mUi->intrActive->isChecked());

    auto subSubSubElem = (subSubElem.ownerDocument()).createElement("OLD_MODEL");
    subSubSubElem.setAttribute("FX", mModelsParams.oldModelParams.getFx());
    subSubSubElem.setAttribute("FY", mModelsParams.oldModelParams.getFy());
    subSubSubElem.setAttribute("CX", mModelsParams.oldModelParams.getCx());
    subSubSubElem.setAttribute("CY", mModelsParams.oldModelParams.getCy());
    subSubSubElem.setAttribute("R2", mModelsParams.oldModelParams.getR2());
    subSubSubElem.setAttribute("R4", mModelsParams.oldModelParams.getR4());
    subSubSubElem.setAttribute("R6", mModelsParams.oldModelParams.getR6());
    subSubSubElem.setAttribute("TX", mModelsParams.oldModelParams.getTx());
    subSubSubElem.setAttribute("TY", mModelsParams.oldModelParams.getTy());
    subSubSubElem.setAttribute("K4", mModelsParams.oldModelParams.getK4());
    subSubSubElem.setAttribute("K5", mModelsParams.oldModelParams.getK5());
    subSubSubElem.setAttribute("K6", mModelsParams.oldModelParams.getK6());
    subSubSubElem.setAttribute("S1", mModelsParams.oldModelParams.getS1());
    subSubSubElem.setAttribute("S2", mModelsParams.oldModelParams.getS2());
    subSubSubElem.setAttribute("S3", mModelsParams.oldModelParams.getS3());
    subSubSubElem.setAttribute("S4", mModelsParams.oldModelParams.getS4());
    subSubSubElem.setAttribute("TAUX", mModelsParams.oldModelParams.getTaux());
    subSubSubElem.setAttribute("TAUY", mModelsParams.oldModelParams.getTauy());
    setXmlQuality(subSubSubElem, mModelsParams.oldModelParams);

    subSubElem.appendChild(subSubSubElem);

    subSubSubElem = (subSubElem.ownerDocument()).createElement("EXT_MODEL");
    subSubSubElem.setAttribute("FX", mModelsParams.extModelParams.getFx());
    subSubSubElem.setAttribute("FY", mModelsParams.extModelParams.getFy());
    subSubSubElem.setAttribute("CX", mModelsParams.extModelParams.getCx());
    subSubSubElem.setAttribute("CY", mModelsParams.extModelParams.getCy());
    subSubSubElem.setAttribute("R2", mModelsParams.extModelParams.getR2());
    subSubSubElem.setAttribute("R4", mModelsParams.extModelParams.getR4());
    subSubSubElem.setAttribute("R6", mModelsParams.extModelParams.getR6());
    subSubSubElem.setAttribute("TX", mModelsParams.extModelParams.getTx());
    subSubSubElem.setAttribute("TY", mModelsParams.extModelParams.getTy());
    subSubSubElem.setAttribute("K4", mModelsParams.extModelParams.getK4());
    subSubSubElem.setAttribute("K5", mModelsParams.extModelParams.getK5());
    subSubSubElem.setAttribute("K6", mModelsParams.extModelParams.getK6());
    subSubSubElem.setAttribute("S1", mModelsParams.extModelParams.getS1());
    subSubSubElem.setAttribute("S2", mModelsParams.extModelParams.getS2());
    subSubSubElem.setAttribute("S3", mModelsParams.extModelParams.getS3());
    subSubSubElem.setAttribute("S4", mModelsParams.extModelParams.getS4());
    subSubSubElem.setAttribute("TAUX", mModelsParams.extModelParams.getTaux());
    subSubSubElem.setAttribute("TAUY", mModelsParams.extModelParams.getTauy());
    setXmlQuality(subSubSubElem, mModelsParams.extModelParams);

    subSubElem.appendChild(subSubSubElem);

    subSubSubElem = (subSubElem.ownerDocument()).createElement("FISHEYE_MODEL");
    subSubSubElem.setAttribute("FX", mModelsParams.fisheyeModelParams.getFx());
    subSubSubElem.setAttribute("FY", mModelsParams.fisheyeModelParams.getFy());
    subSubSubElem.setAttribute("CX", mModelsParams.fisheyeModelParams.getCx());
    subSubSubElem.setAttribute("CY", mModelsParams.fisheyeModelParams.getCy());
    subSubSubElem.setAttribute("K1", mModelsParams.fisheyeModelParams.getFisheyeK1());
    subSubSubElem.setAttribute("K2", mModelsParams.fisheyeModelParams.getFisheyeK2());
    subSubSubElem.setAttribute("K3", mModelsParams.fisheyeModelParams.getFisheyeK3());
    subSubSubElem.setAttribute("K4", mModelsParams.fisheyeModelParams.getFisheyeK4());
    setXmlQuality(subSubSubElem, mModelsParams.fisheyeModelParams);

    subSubElem.appendChild(subSubSubElem);
    subSubElem.setAttribute("LENS_MODEL", mUi->lensModel->currentIndex()); // 0: standard, 1: fisheye
    subSubElem.setAttribute("QUAD_ASPECT_RATIO", mCalibSettings.quadAspectRatio);
    subSubElem.setAttribute("FIX_CENTER", mCalibSettings.fixCenter);
    subSubElem.setAttribute("TANG_DIST", mCalibSettings.tangDist);
    subSubElem.setAttribute("EXT_MODEL_ENABLED", mUi->extModelCheckBox->isChecked());

    // in dateiname darf kein , vorkommen - das blank ", " zur uebersich - beim einlesen wird nur ","
    // genommen und blanks rundherum abgeschnitten, falls von hand editiert wurde
    QStringList fl = mAutoCalib.getCalibFiles();
    for(int i = 0; i < fl.size(); ++i)
    {
        if(QFileInfo(fl.at(i)).isRelative() && QFileInfo::exists(fl.at(i)))
        {
            fl.replace(i, fl.at(i) + ";" + QFileInfo(fl.at(i)).absoluteFilePath());
        }
    }
    subSubElem.setAttribute("CALIB_FILES", fl.join(", "));
    subSubElem.setAttribute("CALIB_VIDEO", mAutoCalib.getCalibVideo());

    if(this->parent())
    {
        auto *parent = dynamic_cast<PGroupBox *>(this->parent()->parent());
        if(parent)
        {
            subSubElem.setAttribute("IMMUTABLE", parent->isImmutable());
        }
    }
    subElem.appendChild(subSubElem);
}

void IntrinsicBox::showRecalibrationDialog()
{
    int ret = PCustom(
        this,
        tr("PeTrack"),
        tr("You have to calibrate again to bring your change into effect"),
        {"Recalibrate", "Continue with current calibration"},
        "Recalibrate");

    if(ret == 0)
    {
        runAutoCalib();
    }
}

void IntrinsicBox::onFxValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setFx(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}

void IntrinsicBox::onFyValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setFy(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}

void IntrinsicBox::onCxValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setCx(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}

void IntrinsicBox::onCyValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setCy(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}

void IntrinsicBox::onR2ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setR2(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}

void IntrinsicBox::onR4ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setR4(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}

void IntrinsicBox::onR6ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setR6(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onS1ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setS1(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onS2ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setS2(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onS3ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setS3(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onS4ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setS4(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onTauxValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setTaux(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onTauyValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setTauy(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onTxValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setTx(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}

void IntrinsicBox::onTyValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setTy(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onK4ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setK4(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onK5ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setK5(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}
void IntrinsicBox::onK6ValueChanged(double d)
{
    IntrinsicCameraParams params = getIntrinsicCameraParams();
    params.setK6(d);
    params.invalidateQuality();
    mUi->intrError->setText(QString("invalid"));

    setCurrentIntrinsicCameraParameters(params);
}

void IntrinsicBox::onBoardSizeXValueChanged(int x)
{
    mAutoCalib.setBoardSizeX(x);
}

void IntrinsicBox::onBoardSizeYValueChanged(int y)
{
    mAutoCalib.setBoardSizeY(y);
}

void IntrinsicBox::onSquareSizeValueChanged(double s)
{
    mAutoCalib.setSquareSize(static_cast<float>(s));
}

void IntrinsicBox::onCalibPatternChanged(int index)
{
    // 0: chessboard, 1: ChArUco
    const bool useCharuco = index == 1;
    mUi->chessboardProperties->setHidden(useCharuco);
    mUi->charucoProperties->setHidden(!useCharuco);
    mAutoCalib.setUseCharuco(useCharuco);
}

void IntrinsicBox::onCharucoBoardChanged()
{
    calib::CharucoBoardSettings board;
    board.boardSize  = cv::Size(mUi->charucoBoardSizeX->value(), mUi->charucoBoardSizeY->value());
    board.squareSize = static_cast<float>(mUi->charucoSquareSize->value());
    board.markerSize = static_cast<float>(mUi->charucoMarkerSize->value());
    // the items of the combobox are in the order of cv::aruco::PredefinedDictionaryType
    board.dictionary = static_cast<cv::aruco::PredefinedDictionaryType>(mUi->charucoDictionary->currentIndex());
    mAutoCalib.setCharucoBoard(board);
}

void IntrinsicBox::setCalibSettings()
{
    mCalibSettings.quadAspectRatio = mUi->quadAspectRatio->isChecked();
    mCalibSettings.fixCenter       = mUi->fixCenter->isChecked();
    mCalibSettings.tangDist        = mUi->tangDist->isChecked();
}

void IntrinsicBox::runAutoCalib()
{
    auto params = mAutoCalib.autoCalib(
        mUi->quadAspectRatio->isChecked(), mUi->fixCenter->isChecked(), mUi->tangDist->isChecked());
    if(params)
    {
        setCalibSettings();
        IntrinsicModelsParameters validParams = std::move(*params);
        mModelsParams.oldModelParams          = validParams.oldModelParams;
        mModelsParams.extModelParams          = validParams.extModelParams;
        mModelsParams.fisheyeModelParams      = validParams.fisheyeModelParams;
        applyCurrentModelParamsToUi();
    }
}
void IntrinsicBox::onCalibFilesClicked()
{
    if(mAutoCalib.openCalibFiles())
    {
        mUi->intrCalc->setEnabled(true);
    }
}

void IntrinsicBox::onCalibVideoClicked()
{
    if(mAutoCalib.openCalibVideo())
    {
        mUi->intrCalc->setEnabled(true);
    }
}

void IntrinsicBox::onExtModelCheckBoxStateChanged()
{
    bool checked = mUi->extModelCheckBox->isChecked();

    mUi->k4->setEnabled(checked);
    mUi->k5->setEnabled(checked);
    mUi->k6->setEnabled(checked);
    mUi->s1->setEnabled(checked);
    mUi->s2->setEnabled(checked);
    mUi->s3->setEnabled(checked);
    mUi->s4->setEnabled(checked);
    mUi->taux->setEnabled(checked);
    mUi->tauy->setEnabled(checked);

    applyCurrentModelParamsToUi();
}

/**
 * @brief Asks the user how to handle the extrinsic calibration after the intrinsic model was changed
 *
 * @return false if the user wants to keep the previous intrinsic model
 */
bool IntrinsicBox::confirmModelChange()
{
    const ExtrinsicParameters standardExtParams{};
    if(standardExtParams == mExtrBox.getExtrinsicParameters())
    {
        return true;
    }
    int ret = PCustom(
        this,
        tr("PeTrack"),
        tr("Using different intrinsic calibration would result in a different extrinsic calibration"),
        {"Delete extrinsic calibration", "Keep intrinsic calibration", "Keep invalid extrinsic calibration"},
        "Delete extrinsic calibration");
    if(ret == 0)
    {
        mExtrBox.setExtrinsicParameters(standardExtParams);
    }
    return ret != 1;
}

void IntrinsicBox::onExtModelCheckBoxClicked()
{
    // clicked only called in user action
    if(!confirmModelChange())
    {
        mUi->extModelCheckBox->setCheckState(mUi->extModelCheckBox->isChecked() ? Qt::Unchecked : Qt::Checked);
    }
}

void IntrinsicBox::onLensModelChanged(int index)
{
    // only called on user changes; loading a project blocks the signal
    if(!confirmModelChange())
    {
        // only two models, so the previous one is the other one
        QSignalBlocker blocker(mUi->lensModel);
        mUi->lensModel->setCurrentIndex(1 - index);
        return;
    }
    updateLensModelUi();
    applyCurrentModelParamsToUi();
}

bool IntrinsicBox::isFisheyeSelected() const
{
    return mUi->lensModel->currentIndex() == static_cast<int>(LensModel::Fisheye);
}

/**
 * @brief Shows only the parameters and options of the selected lens model
 */
void IntrinsicBox::updateLensModelUi()
{
    const bool fisheye = isFisheyeSelected();
    // rows 2-9 of the parameter grid hold the coefficients of the standard model, the rows below the fisheye ones
    constexpr int firstFisheyeRow = 10;
    for(int row = 2; row < mUi->parameterLayout->rowCount(); ++row)
    {
        for(int col = 0; col < mUi->parameterLayout->columnCount(); ++col)
        {
            if(auto *item = mUi->parameterLayout->itemAtPosition(row, col); item && item->widget())
            {
                item->widget()->setHidden((row >= firstFisheyeRow) != fisheye);
            }
        }
    }
    // the fisheye model has neither extended parameters, tangential distortion nor a fixed aspect ratio
    mUi->extModelCheckBox->setEnabled(!fisheye);
    mUi->tangDist->setEnabled(!fisheye);
    mUi->quadAspectRatio->setEnabled(!fisheye);
    onQuadAspectRatioStateChanged(); // fy is only tied to fx if the aspect ratio is fixed
}

IntrinsicCameraParams IntrinsicBox::getIntrinsicCameraParams() const
{
    if(isFisheyeSelected())
    {
        return mModelsParams.fisheyeModelParams;
    }
    if(mUi->extModelCheckBox->isChecked())
    {
        return mModelsParams.extModelParams;
    }
    else
    {
        return mModelsParams.oldModelParams;
    }
}
IntrinsicModelsParameters IntrinsicBox::getBothIntrinsicCameraParams() const
{
    return mModelsParams;
}
void IntrinsicBox::applyCurrentModelParamsToUi()
{
    IntrinsicCameraParams modelParams = getIntrinsicCameraParams();

    setValueBlocked(mUi->fx, modelParams.getFx());
    setValueBlocked(mUi->fy, modelParams.getFy());
    setValueBlocked(mUi->cx, modelParams.getCx());
    setValueBlocked(mUi->cy, modelParams.getCy());
    setValueBlocked(mUi->r2, static_cast<double>(modelParams.getR2()));
    setValueBlocked(mUi->r4, static_cast<double>(modelParams.getR4()));
    setValueBlocked(mUi->tx, static_cast<double>(modelParams.getTx()));
    setValueBlocked(mUi->ty, static_cast<double>(modelParams.getTy()));
    setValueBlocked(mUi->r6, static_cast<double>(modelParams.getR6()));
    setValueBlocked(mUi->k4, static_cast<double>(modelParams.getK4()));
    setValueBlocked(mUi->k5, static_cast<double>(modelParams.getK5()));
    setValueBlocked(mUi->k6, static_cast<double>(modelParams.getK6()));
    setValueBlocked(mUi->s1, static_cast<double>(modelParams.getS1()));
    setValueBlocked(mUi->s2, static_cast<double>(modelParams.getS2()));
    setValueBlocked(mUi->s3, static_cast<double>(modelParams.getS3()));
    setValueBlocked(mUi->s4, static_cast<double>(modelParams.getS4()));
    setValueBlocked(mUi->taux, static_cast<double>(modelParams.getTaux()));
    setValueBlocked(mUi->tauy, static_cast<double>(modelParams.getTauy()));
    // the coefficients of the other lens model are hidden
    setValueBlocked(mUi->fisheyeK1, static_cast<double>(modelParams.getFisheyeK1()));
    setValueBlocked(mUi->fisheyeK2, static_cast<double>(modelParams.getFisheyeK2()));
    setValueBlocked(mUi->fisheyeK3, static_cast<double>(modelParams.getFisheyeK3()));
    setValueBlocked(mUi->fisheyeK4, static_cast<double>(modelParams.getFisheyeK4()));

    if(qIsNaN(modelParams.reprojectionError))
    {
        mUi->intrError->setText(QString("invalid"));
    }
    else
    {
        QString text = QString("%1").arg(modelParams.reprojectionError);
        if(!qIsNaN(modelParams.crossValidationError))
        {
            text += QString(", CV: %1").arg(modelParams.crossValidationError, 0, 'f', 3);
        }
        if(!qIsNaN(modelParams.stdDevs[0]))
        {
            const auto &sd = modelParams.stdDevs;
            text += QString(", σf: %1, σc: %2")
                        .arg(std::max(sd[0], sd[1]), 0, 'f', 2)
                        .arg(std::max(sd[2], sd[3]), 0, 'f', 2);
        }
        mUi->intrError->setText(text);
    }

    emit paramsChanged(modelParams);
}

void IntrinsicBox::checkModelParams(const IntrinsicCameraParams &modelParams)
{
    checkValueValid(mUi->fx, modelParams.getFx());
    checkValueValid(mUi->fy, modelParams.getFy());
    checkValueValid(mUi->cx, modelParams.getCx());
    checkValueValid(mUi->cy, modelParams.getCy());
    checkValueValid(mUi->r2, static_cast<double>(modelParams.getR2()));
    checkValueValid(mUi->r4, static_cast<double>(modelParams.getR4()));
    checkValueValid(mUi->tx, static_cast<double>(modelParams.getTx()));
    checkValueValid(mUi->ty, static_cast<double>(modelParams.getTy()));
    checkValueValid(mUi->r6, static_cast<double>(modelParams.getR6()));
    checkValueValid(mUi->k4, static_cast<double>(modelParams.getK4()));
    checkValueValid(mUi->k5, static_cast<double>(modelParams.getK5()));
    checkValueValid(mUi->k6, static_cast<double>(modelParams.getK6()));
    checkValueValid(mUi->s1, static_cast<double>(modelParams.getS1()));
    checkValueValid(mUi->s2, static_cast<double>(modelParams.getS2()));
    checkValueValid(mUi->s3, static_cast<double>(modelParams.getS3()));
    checkValueValid(mUi->s4, static_cast<double>(modelParams.getS4()));
    checkValueValid(mUi->taux, static_cast<double>(modelParams.getTaux()));
    checkValueValid(mUi->tauy, static_cast<double>(modelParams.getTauy()));
}

void IntrinsicBox::onQuadAspectRatioStateChanged()
{
    const bool fixedAspectRatio = mUi->quadAspectRatio->isChecked() && !isFisheyeSelected();
    mUi->fy->setEnabled(!fixedAspectRatio);
}

void IntrinsicBox::onFixCenterStateChanged()
{
    bool checked = mUi->fixCenter->isChecked();
    mUi->cx->setEnabled(!checked);
    mUi->cy->setEnabled(!checked);
}

void IntrinsicBox::onTangDistStateChanged()
{
    bool checked = mUi->tangDist->isChecked();
    mUi->tx->setEnabled(checked);
    mUi->ty->setEnabled(checked);
}

void IntrinsicBox::onIntrActiveStateChanged(int i)
{
    if(i == Qt::Checked)
    {
        mCalibFilter.enable();
    }
    else if(i == Qt::Unchecked)
    {
        mCalibFilter.disable();
    }
    mUpdateImageCallback();
}
/**
 * @brief Set all extended parameters in the old model to zero
 *
 * In older versions the parameters k4, k5 and k6 were part of the ui but didn't have an actual influence on the
 * calibration. By implementing the extended model these parameters now have an influence and thus old project files
 * with non-zero values for these parameters lead to incorrect calibrations in the newer versions. Setting all extended
 * parameters to zero solves that issue.
 */
void IntrinsicBox::setExtendedParametersInOldModelToZero()
{
    mModelsParams.oldModelParams.setK4(0);
    mModelsParams.oldModelParams.setK5(0);
    mModelsParams.oldModelParams.setK6(0);
    mModelsParams.oldModelParams.setS1(0);
    mModelsParams.oldModelParams.setS2(0);
    mModelsParams.oldModelParams.setS3(0);
    mModelsParams.oldModelParams.setS4(0);
    mModelsParams.oldModelParams.setTaux(0);
    mModelsParams.oldModelParams.setTauy(0);
}
