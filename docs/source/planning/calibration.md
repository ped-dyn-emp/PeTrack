# Performing the Intrinsic and Extrinsic Calibration

Before starting the experiments, the camera(s) need to be calibrated. At first
the intrinsic calibration has to be performed, which corrects for the lens
distortion of the camera. This calibration can only be performed once the
camera settings are finalized and will not be changed afterwards.
Second, the extrinsic calibration is performed, which creates known points in
3D space. This calibration can only be performed once the cameras are safely
mounted and will not be moved again.

## Intrinsic Calibration

### Preparation

To perform the intrinsic calibration you first need to prepare
your [cameras](/planning/camera.md) and gather your tools.
Only when your camera settings for your experiment have been finalized you can
perform the intrinsic calibration.

Regarding tools, we recommend to use a ChArUco board for the calibration. A
ChArUco board is a chessboard with a unique
[ArUco marker](https://docs.opencv.org/4.x/d5/dae/tutorial_aruco_detection.html)
in each white square (Figure 1). Thanks to the markers, PeTrack can detect the
board even if only a part of it is visible in the image. A classic
[chessboard pattern](https://jugit.fz-juelich.de/ped-dyn-emp/petrack/-/wikis/uploads/79770f9bbf41b6bebe9aeabfa5e10e05/pattern.pdf)
is still supported, but it is only detected when it is completely visible.

:::{figure-md} charuco_board
![charuco_board](images/charuco_board.jpg)

Figure 1: ChArUco board with 14 x 9 squares and markers from the dictionary
DICT_5X5_100 (PeTrack's default settings).
:::

The default settings in PeTrack match a board with 14 x 9 squares, a square size
of 4 cm, a marker size of 3 cm and markers from the dictionary `DICT_5X5_100`.
You can download this board as a
{download}`printable PDF (A2) <files/charuco_board.pdf>`. Print it at 100 %
(actual size), not scaled to fit the page.

You can also generate your own board, e.g. with the
[calib.io pattern generator](https://calib.io/pages/camera-calibration-pattern-generator).
Write down the number of squares, the
square size, the marker size and the dictionary: you have to enter exactly these
values in PeTrack later. After printing, measure the square and marker size on
the print, since printers often scale the page slightly.

Print the pattern and fixate it on e.g. such
a [sturdy surface](https://en.wikipedia.org/wiki/Sandwich_panel).
<br>
:::{Note}
The pattern should be completely flat and without wrinkles for the calibration
so printing it on a piece of paper will not
be sufficient!
:::

### Performance

#### ChArUco Board

Record a short video of the board and move the camera **slowly**, so that the
board covers one part of the view after another until it has covered the entire
view in total (Figure 2). Since the board does not need to be completely visible,
you can move it partly out of the image. This way the corners get very close to
the image border, where the lens distortion is strongest and most difficult to
calibrate. An image is used as long as at least 6 corners are detected and they
do not all lie on one line.

Besides covering the whole view, vary the distance and the tilt of the board.
Include close-ups in which the board is strongly tilted towards the camera
(up to 45° and more), as long as PeTrack can still detect it. After the calibration, you
can check with `visualize corners` which corners were used. Images in which the
board is always parallel to the camera make it hard to determine the focal
length and the image center.

:::{figure-md} charuco_coverage
![charuco_coverage](images/charuco_coverage.jpg)

Figure 2: Frames from a ChArUco calibration video. Left: the board is partially
moved out of the view to reach the image border. Middle: the board covers a
corner of the view. Right: tilted close-up.
:::

#### Chessboard

When using a chessboard, it is good to know that only the area starting
from the second row to the outer edge of the chessboard is being used for the
calculation (Figure 3). The chessboard has to be completely visible in an
image, otherwise the image cannot be used.

:::{figure-md} chessboard_border
![chessboard_border](images/chessboard_border.jpg)

Figure 3: Only the area inside the red rectangle will later be used for the
calculation of the intrinsic calibration.
:::

Now record a short video of the chessboard pattern while trying to bring the
area later used for calculation (Figure 3) as close as possible to the edges of
your camera view. Move the camera **slowly** over the chessboard and cover one
side after another until the pattern has in total covered the entire view
(Figure 4).

:::{figure-md} chessboard_coverage
![chessboard_coverage](images/chessboard_coverage.jpg)

Figure 4: Screenshots from a calibration video focusing of specific areas of the
camera view. In total the cover the entire view.
:::

#### Coverage

The reason to cover the entire camera view is that the calibration will only be
applied to the covered area. If only the center is covered, the center will be
well calibrated but the border region will not!
Additionally, try to select an equal number of images covering each side of the
camera view, so the calibration will be applied to the entire view equally. You
can find examples of calibration images covering the entire view, only the
center and heavily the right side of the view in Figure 5.

:::{figure-md} calibration_examples
![calibration_examples](images/calibration_examples.jpg)

Figure 5: 1a: Overlay of calibration images covering entire view, 1b: Good
overall calibration result; 2a: Overlay of calibration images covering only the
center, 2b: Good calibration result in the center, poor result around the
border;
3a: Overlay of calibration images covering heavily the right side, 3b: Good
calibration result on the right side,
poor quality on the left side of the image.
:::

:::{Tip}
Since it is best to take the calibration video on scene at the experiments, take
your time while recording the video. Move extra slow and even move the area of
the pattern used for calibration out of the camera view. When taking images
out of the video you will be able to select the perfect moment in time when the
pattern is closest to the border.
:::

## Extrinsic Calibration

### Preparation

In addition to the intrinsic calibration, an extrinsic calibration must also be
performed on scene. For this we recommend using a sturdy pole e.g. a ranging
pole with a level attached to it (Figure 6). Additionally, a cross laser,
measuring rods and adhesive points can be of great help.

:::{figure-md} ranging_pole_level
![ranging_pole_level](images/ranging_pole_level.png)

Figure 6: Example of a ranging pole and a level that can be attached to the
pole.
:::

::: {Tip}
The pole should be about 2 meters tall to still be close to the head height of
pedestrians while at the same time ensuring that the person performing the
calibration does not accidentally cover the top of the pole.
:::

Before performing the calibration you should decide on a calibration grid that
will be used for the calibration. This grid should be spread over the
experimental area and should be prepared by e.g. putting adhesive points on
known points on the ground. Hereby it is important to place the points very
accurately because even small deviation can cause a big error over the large
distance of the experimental area. You can view an example of a 2 meter by 2
meter coordinate grid in Figure 7.

:::{figure-md} coordinate_grid
![coordinate_grid](images/coordinate_grid.png)

Figure 7: Example of a 2m x 2m coordinate grid. Each put coordinate point is
encircled in red.
:::

:::{Note}
Your coordinate grid should have a size that fits the experimental setup. A
second option is to measure out objects that are in your experimental area and
use them as your coordinate points. However, sometimes it gets tricky to have
them cover the entire experimental area and not only the edges.
:::

Create a sketch of your coordinate grid including measurements. You will need this once you perform the extrinsic calibration in PeTrack. Also note down the time at which you are starting the extrinsic calibration. This will help you to locate the calibration, especially in longer video recordings.

### Performance

The aim of the coordinate grid is to log known 3D points in the experimental
setup. There are already known 2D points through the adhesive points on the
ground and by placing the ranging pole (of known height) on the points, we can
add points from the third dimension.
Use the level that is attached to the pole to check the alignment. When you are
happy with the alignment, make e.g. a rapid movement with the pole. Later when
taking images from the video, you can identify the point in time when the pole
was perfectly aligned by navigating to the last frame before the rapid movement
with the pole.
<br>
Walk through your coordinate grid and log each calibration point to perform the
extrinsic calibration.

:::{Tip}
While performing the calibration, make sure to not stand in between the pole and
the camera.
This will help you to avoid blocking the view to the point on the ground with
your feet or the top of the pole with your head.
:::

After the extrinsic calibration has been recorded, the experiments can be
performed.

