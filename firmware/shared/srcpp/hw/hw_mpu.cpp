#include "hw_mpu.hpp"
#include "hw_hal.hpp"

#include <cassert>
#include <stm32h5xx_hal_cortex.h>

namespace hw::mpu
{
#ifdef STM32H733xx
void init()
{
    // Turn off the MPU while regions are changing.
    HAL_MPU_Disable();

    // Clear all MPU regions.
    for (uint32_t region = MPU_REGION_NUMBER0; region <= MPU_REGION_NUMBER15; region++)
    {
        ARM_MPU_ClrRegion(region);
    }

    // Region 0: no access to 0x60000000-0xDFFFFFFF since there is no external memory connected
    // Subregions 0, 1, 2, 7 are disabled so region only applies to 0x60000000-0xDFFFFFFF
    MPU_Region_InitTypeDef external_memory = {
        .Enable           = MPU_REGION_ENABLE,
        .Number           = MPU_REGION_NUMBER0,
        .BaseAddress      = 0x00000000,
        .Size             = MPU_REGION_SIZE_4GB,
        .SubRegionDisable = 0x87,
        .TypeExtField     = MPU_TEX_LEVEL0,
        .AccessPermission = MPU_REGION_NO_ACCESS,
        .DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE,
        .IsShareable      = MPU_ACCESS_SHAREABLE,
        .IsCacheable      = MPU_ACCESS_NOT_CACHEABLE,
        .IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE,
    };
    HAL_MPU_ConfigRegion(&external_memory);

    // Region 1: RAM (0x20000000-0x3FFFFFFF) can only be read and written but cannot execute instructions.
    MPU_Region_InitTypeDef ram = {
        .Enable           = MPU_REGION_ENABLE,
        .Number           = MPU_REGION_NUMBER1,
        .BaseAddress      = 0x20000000,
        .Size             = MPU_REGION_SIZE_512MB,
        .SubRegionDisable = 0x00,
        .TypeExtField     = MPU_TEX_LEVEL1,
        .AccessPermission = MPU_REGION_FULL_ACCESS,
        .DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE,
        .IsShareable      = MPU_ACCESS_NOT_SHAREABLE,
        .IsCacheable      = MPU_ACCESS_CACHEABLE,
        .IsBufferable     = MPU_ACCESS_BUFFERABLE,
    };
    HAL_MPU_ConfigRegion(&ram);

    // Region 2: no access to 0x00-0x1F so NULL pointer accesses faults.
    MPU_Region_InitTypeDef null_guard = {
        .Enable           = MPU_REGION_ENABLE,
        .Number           = MPU_REGION_NUMBER2,
        .BaseAddress      = 0x00000000,
        .Size             = MPU_REGION_SIZE_32B,
        .SubRegionDisable = 0x00,
        .TypeExtField     = MPU_TEX_LEVEL0,
        .AccessPermission = MPU_REGION_NO_ACCESS,
        .DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE,
        .IsShareable      = MPU_ACCESS_NOT_SHAREABLE,
        .IsCacheable      = MPU_ACCESS_NOT_CACHEABLE,
        .IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE,
    };
    HAL_MPU_ConfigRegion(&null_guard);

    // HAL_MPU_Enable() is not used because it also enables MemManage, which would send MPU faults to its own handler.
    // With MemManage off, MPU faults trigger HardFault.
    // PRIVDEFENA: addresses outside the regions behave as if the MPU were off.
    MPU->CTRL = MPU_CTRL_PRIVDEFENA_Msk | MPU_CTRL_ENABLE_Msk;

    // Make sure the MPU is on before the next instruction.
    // DSB waits for the write above to finish, ISB refetches the following instructions under the new settings.
    __DSB();
    __ISB();
}

void addStackGuard(uint32_t *guard)
{
    uint8_t region = MPU_REGION_NUMBER3;

    // Use the first free region after region 2.
    while (region <= MPU_REGION_NUMBER15)
    {
        MPU->RNR = region;
        if ((MPU->RASR & MPU_RASR_ENABLE_Msk) == 0)
            break;
        region++;
    }
    assert(region <= MPU_REGION_NUMBER15);

    MPU_Region_InitTypeDef stack_guard = {
        .Enable           = MPU_REGION_ENABLE,
        .Number           = region,
        .BaseAddress      = reinterpret_cast<uint32_t>(guard),
        .Size             = MPU_REGION_SIZE_32B,
        .SubRegionDisable = 0x00,
        .TypeExtField     = MPU_TEX_LEVEL0,
        .AccessPermission = MPU_REGION_NO_ACCESS,
        .DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE,
        .IsShareable      = MPU_ACCESS_NOT_SHAREABLE,
        .IsCacheable      = MPU_ACCESS_NOT_CACHEABLE,
        .IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE,
    };
    HAL_MPU_ConfigRegion(&stack_guard);

    // Make sure the MPU is on before the next instruction.
    // DSB waits for the write above to finish, ISB refetches the following instructions under the new settings.
    __DSB();
    __ISB();
}
#elif defined(STM32H562xx)
void init() 
{
    // Turn off the MPU while regions are changing.
    HAL_MPU_Disable();
    
    // Attribute 0: 
    MPU_Attributes_InitTypeDef normal_not_cacheable = {
        .Number             = MPU_ATTRIBUTES_NUMBER0,
        .Attributes         = INNER_OUTER(MPU_NOT_CACHEABLE),
    };
    HAL_MPU_ConfigMemoryAttributes(&normal_not_cacheable);

     // Region 0: SRAM1-3 (0x20000000-0x2009FFFF) can only be read and written but cannot execute instructions.
    MPU_Region_InitTypeDef ram = {
        .Enable           = MPU_REGION_ENABLE,
        .Number           = MPU_REGION_NUMBER0,
        .BaseAddress      = 0x20000000,
        .LimitAddress     = 0x2009FFFF,
        .AttributesIndex  = MPU_ATTRIBUTES_NUMBER0,
        .AccessPermission = MPU_REGION_ALL_RW,
        .DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE,
        .IsShareable      = MPU_ACCESS_NOT_SHAREABLE,
    };
    HAL_MPU_ConfigRegion(&ram);

    // Region 1: OTP, read-only area, UID and calibration data (0x08FFF000-0x08FFFFFF).
    // Must be non-cacheable or causes hardfault if ICACHE is on.
    MPU_Region_InitTypeDef otp = {
        .Enable           = MPU_REGION_ENABLE,
        .Number           = MPU_REGION_NUMBER1,
        .BaseAddress      = 0x08FFF000,
        .LimitAddress     = 0x08FFFFFF,
        .AttributesIndex  = MPU_ATTRIBUTES_NUMBER0,
        .AccessPermission = MPU_REGION_ALL_RO,
        .DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE,
        .IsShareable      = MPU_ACCESS_NOT_SHAREABLE,
    };
    HAL_MPU_ConfigRegion(&otp);
    
    // HAL_MPU_Enable() is not used because it also enables MemManage, which would send MPU faults to its own handler.
    // With MemManage off, MPU faults trigger HardFault.
    // PRIVDEFENA: addresses outside the regions behave as if the MPU were off.
    MPU->CTRL = MPU_CTRL_PRIVDEFENA_Msk | MPU_CTRL_ENABLE_Msk;

    // Make sure the MPU is on before the next instruction.
    // DSB waits for the write above to finish, ISB refetches the following instructions under the new settings.
    __DSB();
    __ISB(); 
}
#endif
} // namespace hw::mpu
