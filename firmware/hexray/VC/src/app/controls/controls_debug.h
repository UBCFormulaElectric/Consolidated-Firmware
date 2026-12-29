#pragma once

// float on the car (packed onto CAN), double in the Simulink build (the Simulink bus elements are double).
// typedef, not using: this header is plain C so Simulink can import the types.
#ifdef TARGET_EMBEDDED
typedef float debug_type;
#else
typedef double debug_type;
#endif

// Debug signals, written by each module at the point it computes them (no recomputation) and read out once per
// cycle by the Simulink wrapper (or packed onto CAN on the car). Plain C so Simulink can import the types.
// All vehicle quantities are in the controller's ISO frame (x fwd, y left, z up).
typedef struct
{
    debug_type kappas[4];      // slip ratio setpoints (targets) chosen by the optimizer (fl, fr, rl, rr)
    debug_type r_fx;           // weighted total Fx residual (sqrt(W_FX) * kN)
    debug_type r_mz;           // weighted yaw moment residual (sqrt(W_MZ) * kNm)
    debug_type fx_setpoint_N;  // requested total Fx
    debug_type mz_setpoint_Nm; // requested yaw moment
    debug_type fx_pred_N;      // model-predicted total Fx at the chosen slips
    debug_type mz_pred_Nm;     // model-predicted yaw moment at the chosen slips
    debug_type attempts; // Levenberg-Marquardt tries in this solve, all iterations (at most MAX_ITER * LM_MAX_TRIES)
} optimizer_info;

typedef struct
{
    debug_type r_ref_radps;    // reference yaw rate
    debug_type r_err_radps;    // r_ref - measured r
    debug_type mz_setpoint_Nm; // yaw controller output: yaw moment request
} yrc_info;

typedef struct
{
    // Only quantities the controller computes itself; raw Simulink inputs are already loggable there.
    debug_type beta_rad;          // body sideslip angle
    debug_type alpha_rad[4];      // tire slip angles
    debug_type fz_N[4];           // estimated normal loads
    debug_type kappa_measured[4]; // measured wheel slip ratios (motor speeds vs estimated v_x in the tire frame)
} veh_state_info;

typedef struct
{
    debug_type accel_request;    // -1..1, fraction of MAX_AX_mps2 (negative = regen)
    debug_type torque_max_Nm[4]; // per-motor torque limits for the speed controller
    debug_type torque_min_Nm[4];
} accel_request_info;

typedef struct
{
    debug_type motor_omega_setpoint_radps[4]; // motor speed setpoints
    debug_type tire_ffb_Nm[4];                // tire force feedforward (motor torque)
    debug_type desired_torque_Nm[4];          // speed controller output, before the brake and power limits
} speed_controller_info;

typedef struct
{
    //     // We apply gain scheduling to the covariance matrices of each step to adapt for changing conditions
    //     // that may affect the accuracy of each step. for example, when the gps is not in its optimal mode
    //     // increase its gain on the covariance which will naturally deprioritize its impact in the EKF.
    //     debug_type predict_gain;
    //     debug_type wheelspeed_gain;
    //     debug_type gps_gain;
    debug_type pred_vx_mps;
    debug_type pred_vy_mps;
    debug_type est_vx_mps;
    debug_type est_vy_mps;
    debug_type pred_wheel_omega_radps[4];
    debug_type covariance[4];  // P of [v_x, v_y], (m/s)^2
    debug_type zero_vx_active; // 1 when the zero-velocity update is applied to v_x this cycle
    debug_type zero_vy_active; // 1 when the zero-velocity update is applied to v_y this cycle
} veh_ekf_info;

typedef struct
{
    debug_type desired_power_W;   // pack (electrical) power of the speed controller torques, motor power / efficiency
    debug_type limited_power_W;   // pack (electrical) power after the power limit and the torque clamp
    debug_type discharge_limit_W; // battery power limits from the BMS
    debug_type charge_limit_W;
} power_limiting_info;

typedef struct
{
    optimizer_info        optimizer;
    yrc_info              yrc;
    veh_state_info        veh_state;
    veh_ekf_info          ekf_info;
    accel_request_info    accel_req;
    power_limiting_info   plim;
    speed_controller_info speed_ctrl;
} tv_debug;

#ifdef __cplusplus
// The one instance, defined in controls.cpp. Only code called from update() writes to it.
extern tv_debug tv_debug_data;
#endif
