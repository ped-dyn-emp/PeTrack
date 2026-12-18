#
# PeTrack - Software for tracking pedestrians movement in videos
# Copyright (C) 2026 Forschungszentrum Jülich GmbH, IAS-7
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.
#
import subprocess
from pathlib import Path

import h5py
import numpy as np


def _read_datasets(path):
    """Return the PeTrack datasets from an .h5 export as structured numpy arrays."""
    data = {}
    with h5py.File(path, "r") as f:
        for name in ("trajectory", "petrack_data", "personal_details"):
            if name in f:
                data[name] = f[name][()]
    return data


def test_hdf5_export(pytestconfig):
    petrack_path = pytestconfig.getoption("path")
    project = "../../../demo/03_tracking/06_tracking_with_trajectories.pet"
    truth_file = Path("../../../demo/03_tracking/06_exported_trajectories.h5")

    export_file = truth_file.with_name(truth_file.stem + "_export.h5")

    subprocess.run(
        [
            petrack_path,
            "-project",
            project,
            "-autosavetracker",
            export_file.resolve(),
            "-platform",
            "offscreen",
        ],
        check=True,
    )

    assert export_file.exists(), f"Missing export file: {export_file}"

    truth = _read_datasets(truth_file)
    export = _read_datasets(export_file)

    # same datasets (trajectory / petrack_data / personal_details) present
    assert set(export) == set(truth), (
        f"dataset mismatch: truth {sorted(truth)} vs export {sorted(export)}"
    )

    for name in truth:
        t, e = truth[name], export[name]
        assert e.shape == t.shape, f"{name}: row count {e.shape} != {t.shape}"
        assert e.dtype.names == t.dtype.names, (
            f"{name}: columns {e.dtype.names} != {t.dtype.names}"
        )
        for col in t.dtype.names:
            tc, ec = t[col], e[col]
            if tc.dtype.kind in "fiu":  # numeric columns: compare with a tolerance
                np.testing.assert_allclose(
                    ec, tc, rtol=0, atol=1e-4, err_msg=f"{name}/{col} differs"
                )
            else:  # strings (e.g. comment): compare exactly
                assert list(ec) == list(tc), f"{name}/{col} differs"