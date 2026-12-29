#pragma once

#include "controls/controls.hpp"
#include "controls/datatypes/vehicle_state.hpp"
#include "controls/datatypes/wheel_set.hpp"

/**
 * Control allocation: shares the requested total Fx and yaw moment over the four wheels, using Gauss-Newton
 * optimization.
 *
 * Minimizes a weighted cost function over per-wheel slip ratios:
 *   J(kappa) = W_FX * (sum_i Fx_i(kappa_i) - m * ax_setpoint)^2
 *            + W_MZ * (Mz(kappa) - mz_setpoint)^2
 *            + W_R  * sum_i kappa_i^2
 * (forces in kN and moments in kNm inside the solver)
 *
 * Outputs per-wheel optimal slip ratios using the caller-provided per-wheel tire models.
 */
namespace app::controls::allocation
{
/**
 * Run Gauss-Newton iterations to find optimal slip ratios.
 * @param state current vehicle state
 * @param ax_setpoint_mps2 requested longitudinal acceleration in m/s^2
 * @param mz_setpoint_Nm requested yaw moment in Nm (ISO 8855, positive = left), from the yaw rate controller
 * @return Per-wheel optimal slip ratios
 */
[[nodiscard]] wheel_set<float>
    optimize(const VehicleState &state, float ax_setpoint_mps2, float mz_setpoint_Nm, const ControlsConfig &config);

void reset();
} // namespace app::controls::allocation
