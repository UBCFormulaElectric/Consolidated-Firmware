#include "hw_gpios.hpp"
#include "main.h"

const hw::gpio f_inv_en(F_INV_EN_GPIO_Port, F_INV_EN_Pin);
const hw::gpio f_inv_pg(F_INV_PG_GPIO_Port, F_INV_PG_Pin);
const hw::gpio r_inv_en(R_INV_EN_GPIO_Port, R_INV_EN_Pin);
const hw::gpio r_inv_pg(R_INV_PG_GPIO_Port, R_INV_PG_Pin);
const hw::gpio dam_en(DAM_EN_GPIO_Port, DAM_EN_Pin);
const hw::gpio dam_pg(DAM_PG_GPIO_Port, DAM_PG_Pin);
const hw::gpio bms_en(BMS_EN_GPIO_Port, BMS_EN_Pin);
const hw::gpio bms_pg(BMS_PG_GPIO_Port, BMS_PG_Pin);
const hw::gpio boost_pg(BOOST_PG_GPIO_Port, BOOST_PG_Pin);
const hw::gpio rsm_en(RSM_EN_GPIO_Port, RSM_EN_Pin);
const hw::gpio rsm_pg(RSM_PG_GPIO_Port, RSM_PG_Pin);
const hw::gpio rr_pump_en(RR_PUMP_EN_GPIO_Port, RR_PUMP_EN_Pin);
const hw::gpio rr_pump_pgood(RR_PUMP_PGOOD_GPIO_Port, RR_PUMP_PGOOD_Pin);
const hw::gpio rl_pump_en(RL_PUMP_EN_GPIO_Port, RL_PUMP_EN_Pin);
const hw::gpio rl_pump_pgood(RL_PUMP_PGOOD_GPIO_Port, RL_PUMP_PGOOD_Pin);
const hw::gpio pcm_en(PCM_EN_GPIO_Port, PCM_EN_Pin);
const hw::gpio l_rad_fan_en(L_RAD_FAN_EN_GPIO_Port, L_RAD_FAN_EN_Pin);
const hw::gpio l_rad_fan_pg(L_RAD_FAN_PG_GPIO_Port, L_RAD_FAN_PG_Pin);
const hw::gpio r_rad_fan_en(R_RAD_FAN_EN_GPIO_Port, R_RAD_FAN_EN_Pin);
const hw::gpio r_rad_fan_pg(R_RAD_FAN_PG_GPIO_Port, R_RAD_FAN_PG_Pin);
const hw::gpio front_en(FRONT_EN_GPIO_Port, FRONT_EN_Pin);
const hw::gpio front_pg(FRONT_PG_GPIO_Port, FRONT_PG_Pin);
const hw::gpio sb_shdn_3v3_out(SB_SHDN_3V3_OUT_GPIO_Port, SB_SHDN_3V3_OUT_Pin);
const hw::gpio bat_chrg_mode(BAT_CHRG_MODE_GPIO_Port, BAT_CHRG_MODE_Pin);
const hw::gpio bat_chrg_en(BAT_CHRG_nSHDN_GPIO_Port, BAT_CHRG_nSHDN_Pin);
const hw::gpio imu_fsync(IMU_FSYNC_GPIO_Port, IMU_FSYNC_Pin);
const hw::gpio pwr_mtr_alert(PWR_MTR_nALERT_GPIO_Port, PWR_MTR_nALERT_Pin, true);
const hw::gpio boot(BOOT_GPIO_Port, BOOT_Pin);
const hw::gpio led(LED_GPIO_Port, LED_Pin);
const hw::gpio rr_ilck_3v3_out(RR_ILCK_3V3_OUT_GPIO_Port, RR_ILCK_3V3_OUT_Pin);
const hw::gpio tsms_3v3_out(TSMS_3V3_OUT_GPIO_Port, TSMS_3V3_OUT_Pin);
const hw::gpio imu_cs1(IMU_CS1_GPIO_Port, IMU_CS1_Pin);
const hw::gpio imu_cs2(IMU_CS2_GPIO_Port, IMU_CS2_Pin);
const hw::gpio imu_cs3(IMU_CS3_GPIO_Port, IMU_CS3_Pin);
const hw::gpio inertia_3v3_out(INERTIA_3V3_OUT_GPIO_Port, INERTIA_3V3_OUT_Pin);
const hw::gpio misc_fuse_pg(MISC_FUSE_PG_GPIO_Port, MISC_FUSE_PG_Pin);
const hw::gpio misc_fuse_en(MISC_FUSE_EN_GPIO_Port, MISC_FUSE_EN_Pin);
const hw::gpio bat_mtr_alert(BAT_MTR_nALERT_GPIO_Port, BAT_MTR_nALERT_Pin, true);

#ifndef USE_CHIMERA
#include "io_batteryMonitoring.hpp"
// Battery Monitoring Alert interrupt handler

void HAL_GPIO_EXTI_Callback(const uint16_t GPIO_Pin)
{
    if (GPIO_Pin == bat_mtr_alert.getPin())
    {
#if defined(REFACTORED_CODE_BUILD) && REFACTORED_CODE_BUILD
        io::batteryMonitoring::alertHandler();
#else
        io::batteryMonitoring::alert_handler();
#endif
    }
}
#endif
