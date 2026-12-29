#pragma once

#include "controls/datatypes/wheel_set.hpp"

#include <algorithm>

namespace app::controls::actuation
{
namespace detail
{
    /**
     * Lowers the two torques of one axle so their sum is at most max_axle_Nm. Both wheels drop by the same amount
     * (keeps the yaw split); if one goes below its limit, the other wheel takes the rest. Assumes max_axle_Nm >= the
     * sum of the two lower limits.
     */
    inline void limitAxle(
        float      &left_Nm,
        float      &right_Nm,
        const float min_left_Nm,
        const float min_right_Nm,
        const float max_axle_Nm)
    {
        const float excess_Nm = left_Nm + right_Nm - max_axle_Nm;
        if (excess_Nm <= 0.0f)
        {
            return;
        }

        left_Nm -= excess_Nm / 2.0f;
        right_Nm -= excess_Nm / 2.0f;

        if (left_Nm < min_left_Nm)
        {
            right_Nm -= min_left_Nm - left_Nm;
            left_Nm = min_left_Nm;
        }
        else if (right_Nm < min_right_Nm)
        {
            left_Nm -= min_right_Nm - right_Nm;
            right_Nm = min_right_Nm;
        }
    }
} // namespace detail

/**
 * Lowers the torques so the sum on each axle is at most max_axle_Nm, so torque does not move between the axles (brake
 * balance). Both wheels on an axle drop by the same amount (keeps the yaw split); if one goes below its limit, the
 * other wheel takes the rest. Assumes max_axle_Nm >= the sum of the axle's two lower limits.
 * @param torque_Nm per-wheel torque requests in Nm
 * @param torque_min_Nm per-wheel lower torque limits in Nm
 * @param max_axle_Nm upper limit for the sum of the two torques on each axle in Nm
 * @return the lowered per-wheel torque requests in Nm
 */
inline wheel_set<float>
    limitAxleTorque(wheel_set<float> torque_Nm, const wheel_set<float> &torque_min_Nm, const float max_axle_Nm)
{
    detail::limitAxle(torque_Nm.fl, torque_Nm.fr, torque_min_Nm.fl, torque_min_Nm.fr, max_axle_Nm);
    detail::limitAxle(torque_Nm.rl, torque_Nm.rr, torque_min_Nm.rl, torque_min_Nm.rr, max_axle_Nm);
    return torque_Nm;
}

/**
 * Scales the net positive torque on each axle by drive_factor, in the same way as limitAxleTorque() (per axle, same
 * drop on both wheels). A net negative axle torque (regen) does not change. drive_factor 1 changes nothing, 0 gives
 * limitAxleTorque(torque_Nm, torque_min_Nm, 0).
 * @param torque_Nm per-wheel torque requests in Nm
 * @param torque_min_Nm per-wheel lower torque limits in Nm (assumed <= 0)
 * @param drive_factor 0..1, fraction of the net positive axle torque that is kept
 * @return the lowered per-wheel torque requests in Nm
 */
inline wheel_set<float>
    derateAxleTorque(wheel_set<float> torque_Nm, const wheel_set<float> &torque_min_Nm, const float drive_factor)
{
    const float max_front_Nm = drive_factor * std::max(torque_Nm.fl + torque_Nm.fr, 0.0f);
    const float max_rear_Nm  = drive_factor * std::max(torque_Nm.rl + torque_Nm.rr, 0.0f);
    detail::limitAxle(torque_Nm.fl, torque_Nm.fr, torque_min_Nm.fl, torque_min_Nm.fr, max_front_Nm);
    detail::limitAxle(torque_Nm.rl, torque_Nm.rr, torque_min_Nm.rl, torque_min_Nm.rr, max_rear_Nm);
    return torque_Nm;
}
} // namespace app::controls::actuation
