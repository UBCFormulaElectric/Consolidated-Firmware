#include <gtest/gtest.h>
#include "test/test_FSMBase.hpp"
#include "util_errorCodes.hpp"
#include "app_canTx.hpp"
#include "io_imus.hpp"
#include "fsmMocks.hpp"
#include "app_imu.hpp"

class FSMImuTest : public FSMBaseTest
{
};

TEST_F(FSMImuTest, Accel_Gyro_Test)
{
    io::imus::imu_front.set_AccelX(1.0f);
    io::imus::imu_front.set_AccelY(2.0f);
    io::imus::imu_front.set_AccelZ(-3.0f);
    io::imus::imu_front.set_GyroRoll(10.0f);
    io::imus::imu_front.set_GyroPitch(20.0f);
    io::imus::imu_front.set_GyroYaw(-30.0f);

    app::imu::broadcast();
}