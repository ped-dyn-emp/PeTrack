# Intrinsic Calibration

## Image Preparation

During the experiments, a [calibration pattern](/planning/calibration.md) was filmed with the same camera
settings as used during the experiment. PeTrack supports two kinds of patterns: a ChArUco board (recommended)
and a classic chessboard. To use the recording for the intrinsic calibration, you need single images out of the video.
You can either let PeTrack pick suitable frames from the video (`calib from video`, see below) or take screenshots
yourself, e.g. with [Gimp](https://www.gimp.org/). Screenshots must have the same pixel dimensions as the video
recording.

:::{Important}
Make sure to select images that together fill out the entire area of interest from the video! Keep the images per
side balanced so a particular view is not overrepresented. [More Information...](/planning/calibration.md)
:::

## The Intrinsic Parameters Section

After opening PeTrack, select the calibration tab in the [tab view](/user_interface/user_interface.md).
For the intrinsic calibration we will focus on the `intrinsic parameters` section of the calibration tab.

:::{figure-md} intrinsic-calib-section
![intrinsic_calib_section](images/intrinsic_calibration_section.png){width=300px}

Intrinsic calibration section in PeTrack
:::

From top to bottom, the section contains:

- the `active` checkbox, which applies the calibration to the video, and the [quality measures](#quality-measures)
  of the current calibration,
- the `lens model` selection (see [Lens Models](#lens-models)),
- the parameters of the selected lens model (focal length, center and distortion coefficients),
- the calibration options `tang. dist.`, `quad. aspect ratio`, `fix center` and `ext. model`,
- the [calibration pattern](#calibration-pattern) and its dimensions,
- the buttons `calib from images`, `calib from video` and `calc`, and the `visualize corners` checkbox.

(calibration-pattern)=

## Calibration Pattern

Before starting the calibration, select the pattern you recorded in the pattern drop-down and enter its
dimensions. The settings apply to both `calib from video` and `calc`.

:::{figure-md} intrinsic-charuco-settings
![intrinsic_charuco_settings](images/intrinsic_charuco_settings.png){width=450px}

Settings of the ChArUco board
:::

### ChArUco

A ChArUco board is a chessboard with an [ArUco marker](https://docs.opencv.org/4.x/d5/dae/tutorial_aruco_detection.html)
in every white square. The markers tell PeTrack which part of the board it is looking at, so the board does
**not** have to be completely visible in an image. This makes it much easier to get detected corners close to
the image border, where the lens distortion is strongest. Images in which only a part of the board is visible are
used as long as at least 6 corners are detected and these corners do not all lie on one line.

The settings have to match your printed board exactly:

| Setting           | Meaning                                                                                       | Default      |
| ----------------- | --------------------------------------------------------------------------------------------- | ------------ |
| `board size: x/y` | Number of **squares** in a row / column (not inner corners as for the chessboard)             | 14 x 9       |
| `square size`     | Side length of one square in cm                                                               | 4.0 cm       |
| `marker size`     | Side length of the ArUco marker inside a white square in cm (must be smaller than the square) | 3.0 cm       |
| `dictionary`      | ArUco dictionary the markers were generated from                                              | DICT_5X5_100 |

:::{Tip}
If the board is not detected at all, check the dictionary and the board size first. A board that was generated with
a different number of squares or a different dictionary will not be found, even if it looks similar.
:::

### Chessboard

For the chessboard, enter the number of **inner corners** per row and column (`board size: x/y`) and the
`square size` in cm. The chessboard has to be completely visible in an image to be detected. Images showing only
part of it are skipped.

## PeTrack Workflow

:::{Tip}
To be able to see the changes that occur or the quality of the calibration, it can be helpful to load e.g.
a video of the experiments into PeTrack. For that, drag a video into the [tab view](/user_interface/user_interface.md)
of PeTrack.
:::

1. Select the calibration pattern and enter its dimensions (see [above](#calibration-pattern)).
2. Select the calibration images:
   - If you already have images, click `calib from images` and select them from your local storage.
   - If you only have a video, click `calib from video`. After selecting the video, you are asked for a directory in
     which PeTrack saves the frames it chooses. A progress dialog shows how far the search is and how many good
     samples have been found. PeTrack keeps a frame only if it differs enough from the
     ones already chosen (size, tilt and position of the board in the image).
3. Click `calc` to start the calibration. While the corners are being detected, the calibration images appear in the
   video view with the detected corners drawn on top. Afterwards a busy indicator (`Calibrating lens models...`) is shown while the lens models are
   computed. This step cannot be canceled and may take a while for many images.
4. After the calculation, your initially loaded video is shown again. Check the `active` checkbox at the top of the
   section to apply the calibration.

:::{figure-md} intrinsic-charuco-detection
![intrinsic_charuco_detection](images/intrinsic_charuco_detection.png)

Detected ChArUco corners in a calibration image. The board may leave the image partially.
:::

You can check the quality of the calibration by checking whether straight lines in the original setup are now
displayed straight in PeTrack as well. If you have used a wide-angle lens, the fisheye effect of the lens should be
gone as well. In addition, PeTrack reports some [quality measures](#quality-measures).

:::{figure-md} pre_post_intrinsic
![pre_post_intrinsic](images/pre_post_intrinsic_new.jpg)

Pre intrinsic calibration vs. Post intrinsic calibration.
:::

If you are not happy with the outcome of the calibration, you can load different images and trigger
a new calculation. Make sure that your area of interest in the video is well straightened before moving on.
Note that you lose parts of your image in the post-intrinsic image. If you lost too much, you can try to use the
`border` in the `filter before` box. This will enlarge your image and give you back some lost parts. Note that
the enlarged image will have a higher calibration error in the outer parts!

### Visualize Corners

With the `visualize corners` checkbox, PeTrack draws all corners that were used by the last calibration on top of
the video as blue dots. If the calibration is active, the dots are drawn at their undistorted positions. This gives a
quick overview of which parts of the image are covered by calibration data: areas without dots are extrapolated by
the model and are less reliable. Use it to decide where you need more calibration images.

:::{figure-md} intrinsic-visualize-corners
![intrinsic_visualize_corners](images/intrinsic_visualize_corners.png)

All corners used for the calibration, drawn over the undistorted video
:::

:::{Note}
The corners are only kept until PeTrack is closed. They are not stored in the project file.
:::

(lens-models)=

## Lens Models

A single click on `calc` computes three lens models from the same images. You can switch between them afterwards
without calibrating again.

| Lens model               | Selection                                      | Distortion parameters                                |
| ------------------------ | ---------------------------------------------- | ---------------------------------------------------- |
| Standard (Brown–Conrady) | `lens model`: standard, `ext. model` unchecked | radial 2nd, 4th, 6th order, tangential x/y           |
| Extended                 | `lens model`: standard, `ext. model` checked   | additionally k4–k6, thin prism s1–s4, tilt taux/tauy |
| Fisheye (Kannala–Brandt) | `lens model`: fisheye                          | k1–k4                                                |

- The **standard** model is sufficient for most cameras with a moderate field of view.
- The **extended** model has more parameters and can describe stronger or more irregular distortions. With few or
  badly distributed images, it tends to overfit. Compare its [cross-validation value](#quality-measures) to the
  standard model before using it.
- The **fisheye** model is meant for lenses with a large field of view (wide-angle and fisheye lenses), where the
  standard model often fails at the image border. When it is selected, only the fisheye coefficients are shown and
  the checkboxes `ext. model`, `tang. dist.` and `quad. aspect ratio` are disabled.

:::{figure-md} intrinsic-fisheye-model
![intrinsic_fisheye_model](images/intrinsic_fisheye_model.png){width=400px}

Parameters of the fisheye lens model
:::

Choose the model by comparing the quality measures of the models and by looking at the undistorted video,
especially near the image border.

:::{Important}
The extrinsic calibration depends on the intrinsic calibration. If an extrinsic calibration already exists and you
change the lens model or toggle `ext. model`, PeTrack asks how to proceed: delete the extrinsic calibration, keep
the previous intrinsic model, or keep the (now invalid) extrinsic calibration.
:::

### Calibration Options

The options are used by the next click on `calc`:

`tang. dist.`
: Also estimate the tangential distortion. If unchecked, it is fixed to 0.

`quad. aspect ratio`
: Assume square pixels, i.e. the same focal length in x and y.

`fix center`
: Keep the image center fixed at the middle of the image instead of estimating it.

All parameters can also be edited by hand. As soon as a parameter is changed manually, the quality measures are
shown as `invalid`, because they no longer belong to the shown parameters.

(quality-measures)=

## Quality Measures

After a calibration, PeTrack shows up to three values next to `Error [px]:` for the selected lens model, for
example:

```text
Error [px]: 1.32872, CV: 2.057, σf: 0.60, σc: 1.16
```

Hover over the values to see a short explanation.

Reprojection error
: How well the model fits the detected corners, in pixels. A low
reprojection error alone does **not** mean the calibration is good: a model with many parameters can fit the
calibration images well and still be wrong in other parts of the image.

`CV` (cross-validation)
: PeTrack splits the images into two halves (every second image), calibrates the model on each half and compares
how differently the two models map the image, in pixels, averaged over all parts of the image that contain detected
corners. If both halves lead to nearly the same model, the images determine the model well. Large values mean
too few images, or images that are too similar to each other. This value is the best indicator for comparing the
lens models and for deciding whether more images are needed.

`σf`, `σc`
: Estimated standard deviation of the focal length (`σf`) and the image center (`σc`) in pixels (the larger of the x
and y value is shown). Large values mean that the images do not determine these parameters well. Tilted close-ups
of the board help. These values are not available for the fisheye model and are not shown there.

:::{Important}
Note that you have to finalize your intrinsic calibration before moving on!
The extrinsic calibration can only be performed if an intrinsic calibration is loaded and applied!
:::
