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

#include <Highs.h>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("binary integer program", "[highs]")
{
    // min -x_0 - x_1  u.d.N. x0 + x1 <= 1, x binär  -> Optimum -1
    HighsLp lp;
    lp.num_col_          = 2;
    lp.num_row_          = 1;
    lp.col_cost_         = {-1.0, -1.0};
    lp.col_lower_        = {0.0, 0.0};
    lp.col_upper_        = {1.0, 1.0};
    lp.row_lower_        = {-kHighsInf};
    lp.row_upper_        = {1.0};
    lp.a_matrix_.format_ = MatrixFormat::kColwise;
    lp.a_matrix_.start_  = {0, 1, 2};
    lp.a_matrix_.index_  = {0, 0};
    lp.a_matrix_.value_  = {1.0, 1.0};
    lp.integrality_      = {HighsVarType::kInteger, HighsVarType::kInteger};

    Highs highs;
    REQUIRE(highs.setOptionValue("output_flag", false) == HighsStatus::kOk);
    REQUIRE(highs.passModel(lp) == HighsStatus::kOk);
    REQUIRE(highs.run() == HighsStatus::kOk);
    REQUIRE(highs.getModelStatus() == HighsModelStatus::kOptimal);
    REQUIRE(highs.getInfo().objective_function_value == Catch::Approx(-1.0));
}
