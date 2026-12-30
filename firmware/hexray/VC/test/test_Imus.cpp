#include <gtest/gtest.h>
#include "test/test_VCBase.hpp"
#include "app_imu.hpp"

#include "vc_fakes.hpp"
#include "util_errorCodes.hpp"
#include "app_canTx.hpp"
#include "app_canRx.hpp"

class VCImuTest : public VCBaseTest
{
};

// // IMU1
// TEST_F(VCImuTest, Imu1_Accel_Gyro_Test)
// {
//     io::imus::IMU1.set_AccelX(1.0f);
//     io::imus::IMU1.set_AccelY(2.0f);
//     io::imus::IMU1.set_AccelZ(3.0f);
//     io::imus::IMU1.set_GyroRoll(4.0f);
//     io::imus::IMU1.set_GyroPitch(5.0f);
//     io::imus::IMU1.set_GyroYaw(6.0f);

//     LetTimePass(1);

//     app::imus::broadcast();

//     LetTimePass(1);

//     ASSERT_FLOAT_EQ(1.0f, app::can_tx::VC_Imu1AccelX_get());
//     ASSERT_FLOAT_EQ(2.0f, app::can_tx::VC_Imu1AccelY_get());
//     ASSERT_FLOAT_EQ(3.0f, app::can_tx::VC_Imu1AccelZ_get());
//     ASSERT_FLOAT_EQ(4.0f, app::can_tx::VC_Imu1GyroX_get());
//     ASSERT_FLOAT_EQ(5.0f, app::can_tx::VC_Imu1GyroY_get());
//     ASSERT_FLOAT_EQ(6.0f, app::can_tx::VC_Imu1GyroZ_get());
// }

// IMU REORIENTATION
TEST_F(VCImuTest, Imu1_Accel_Gyro_Test)
{
    app::imus::setReorient(
        app::reorient::ImuReorient(0.05f, 0.0f, -0.01f, 0.0f, -0.4f, -0.26f, -0.05f, 0.0f, 0.99f, 0.0f));

    io::imus::IMU1.set_AccelX(-0.05f);
    io::imus::IMU1.set_AccelY(0.0f);
    io::imus::IMU1.set_AccelZ(0.99f);
    io::imus::IMU1.set_GyroRoll(0.0f);
    io::imus::IMU1.set_GyroPitch(0.0f);
    io::imus::IMU1.set_GyroYaw(0.0f);

    LetTimePass(1);

    app::imus::broadcast();

    LetTimePass(1);

    // Bias-corrected accel is (-0.10, 0, 1.00). The rotation puts all of it on z
    // and preserves its magnitude: sqrt(0.10^2 + 1.00^2) = sqrt(1.01).
    // Bias-corrected gyro is (0, 0.4, 0.26), rotated by beta = atan(0.1).
    constexpr float tol = 1e-5f;

    EXPECT_NEAR(0.0f, app::can_tx::VC_Imu1AccelX_get(), tol);
    EXPECT_NEAR(0.0f, app::can_tx::VC_Imu1AccelY_get(), tol);
    EXPECT_NEAR(1.004988f, app::can_tx::VC_Imu1AccelZ_get(), tol);
    EXPECT_NEAR(0.025871f, app::can_tx::VC_Imu1GyroX_get(), tol);
    EXPECT_NEAR(0.4f, app::can_tx::VC_Imu1GyroY_get(), tol);
    EXPECT_NEAR(0.258710f, app::can_tx::VC_Imu1GyroZ_get(), tol);
}

// ERROR
TEST_F(VCImuTest, Imu1_Accel_Error_Returns_Early)
{
    io::imus::IMU1.imu_status_set(false);
    LetTimePass(1);
    app::imus::init();
    LetTimePass(1);

    // CAN values should remain at default (0.0f)
    ASSERT_EQ(true, app::can_tx::VC_Info_Imu1InitFailed_get());
}