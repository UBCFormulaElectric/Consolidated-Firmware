#include "hw_mpu.hpp"
#include "hw_hal.hpp"
#include <cassert>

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

    // Region 0:
    // No access to external memory and devices
    // Covers 0x60000000-0xDFFFFFFF
    // No access to SRAM 1, SRAM 2, SRAM 4, backup SRAM and reserved memory.
    // Covers 0x20000000-0x3FFFFFFF but regions 1, 2, 5 override 0x20000000-0x2001FFFF and 0x24000000-0x2404FFFF
    // Subregions 0, 2, 7 are disabled
    MPU_Region_InitTypeDef no_access{};
    no_access.Enable           = MPU_REGION_ENABLE;
    no_access.Number           = MPU_REGION_NUMBER0;
    no_access.BaseAddress      = 0x00000000;
    no_access.Size             = MPU_REGION_SIZE_4GB;
    no_access.SubRegionDisable = 0x85;
    no_access.AccessPermission = MPU_REGION_NO_ACCESS;
    HAL_MPU_ConfigRegion(&no_access);

    // Region 1:
    // DTCM is normal, non-cacheable memory that cannot execute instructions
    // Covers 0x20000000-0x2001FFFF and overrides region 0
    MPU_Region_InitTypeDef dtcm{};
    dtcm.Enable           = MPU_REGION_ENABLE;
    dtcm.Number           = MPU_REGION_NUMBER1;
    dtcm.BaseAddress      = 0x20000000;
    dtcm.Size             = MPU_REGION_SIZE_128KB;
    dtcm.SubRegionDisable = 0x00;
    dtcm.TypeExtField     = MPU_TEX_LEVEL1;
    dtcm.AccessPermission = MPU_REGION_FULL_ACCESS;
    dtcm.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
    dtcm.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;
    dtcm.IsCacheable      = MPU_ACCESS_NOT_CACHEABLE;
    dtcm.IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE;
    HAL_MPU_ConfigRegion(&dtcm);

    // Region 2:
    // AXI SRAM is normal, write-back cacheable memory that cannot execute instructions
    // Covers 0x24000000-0x2404FFFF and overrides region 0
    // Subregions 5, 6, 7 are disabled
    MPU_Region_InitTypeDef axi_sram{};
    axi_sram.Enable           = MPU_REGION_ENABLE;
    axi_sram.Number           = MPU_REGION_NUMBER2;
    axi_sram.BaseAddress      = 0x24000000;
    axi_sram.Size             = MPU_REGION_SIZE_512KB;
    axi_sram.SubRegionDisable = 0xE0;
    axi_sram.TypeExtField     = MPU_TEX_LEVEL1;
    axi_sram.AccessPermission = MPU_REGION_FULL_ACCESS;
    axi_sram.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
    axi_sram.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;
    axi_sram.IsCacheable      = MPU_ACCESS_CACHEABLE;
    axi_sram.IsBufferable     = MPU_ACCESS_BUFFERABLE;
    HAL_MPU_ConfigRegion(&axi_sram);

    // Region 3:
    // ITCM is normal, non-cacheable, read-only memory that can execute instructions
    // Covers 0x00000000-0x0000FFFF but region 4 overrides 0x00000000-0x000003FF
    MPU_Region_InitTypeDef itcm{};
    itcm.Enable           = MPU_REGION_ENABLE;
    itcm.Number           = MPU_REGION_NUMBER3;
    itcm.BaseAddress      = 0x00000000;
    itcm.Size             = MPU_REGION_SIZE_64KB;
    itcm.SubRegionDisable = 0x00;
    itcm.TypeExtField     = MPU_TEX_LEVEL1;
    itcm.AccessPermission = MPU_REGION_PRIV_RO_URO;
    itcm.DisableExec      = MPU_INSTRUCTION_ACCESS_ENABLE;
    itcm.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;
    itcm.IsCacheable      = MPU_ACCESS_NOT_CACHEABLE;
    itcm.IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE;
    HAL_MPU_ConfigRegion(&itcm);

    // Region 4:
    // No access so NULL pointer accesses fault
    // Covers 0x00000000-0x000003FF and overrides region 3
    MPU_Region_InitTypeDef null_guard{};
    null_guard.Enable           = MPU_REGION_ENABLE;
    null_guard.Number           = MPU_REGION_NUMBER4;
    null_guard.BaseAddress      = 0x00000000;
    null_guard.Size             = MPU_REGION_SIZE_1KB;
    null_guard.SubRegionDisable = 0x00;
    null_guard.AccessPermission = MPU_REGION_NO_ACCESS;
    HAL_MPU_ConfigRegion(&null_guard);

    // Region 5:
    // DMA buffers and the boot request are normal, non-cacheable memory that cannot execute instructions
    // Covers 0x24000000-0x24000FFF and overrides region 2
    MPU_Region_InitTypeDef noncacheable{};
    noncacheable.Enable           = MPU_REGION_ENABLE;
    noncacheable.Number           = MPU_REGION_NUMBER5;
    noncacheable.BaseAddress      = 0x24000000;
    noncacheable.Size             = MPU_REGION_SIZE_4KB;
    noncacheable.SubRegionDisable = 0x00;
    noncacheable.TypeExtField     = MPU_TEX_LEVEL1;
    noncacheable.AccessPermission = MPU_REGION_FULL_ACCESS;
    noncacheable.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
    noncacheable.IsShareable      = MPU_ACCESS_SHAREABLE;
    noncacheable.IsCacheable      = MPU_ACCESS_NOT_CACHEABLE;
    noncacheable.IsBufferable     = MPU_ACCESS_NOT_BUFFERABLE;
    HAL_MPU_ConfigRegion(&noncacheable);

    // HAL_MPU_Enable() is not used because it also enables MemManage, which would send MPU faults to its own handler.
    // With MemManage off, MPU faults trigger HardFault.
    // PRIVDEFENA allows addresses outside the regions behave as if the MPU were off.
    MPU->CTRL = MPU_CTRL_PRIVDEFENA_Msk | MPU_CTRL_ENABLE_Msk;

    // Make sure the MPU is on before the next instruction.
    // DSB waits for the write above to finish, ISB refetches the following instructions under the new settings.
    __DSB();
    __ISB();
}

void addStackGuard(uint32_t *guard)
{
    uint8_t region = MPU_REGION_NUMBER6;

    // Use the first free region after region 5.
    while (region <= MPU_REGION_NUMBER15)
    {
        MPU->RNR = region;
        if ((MPU->RASR & MPU_RASR_ENABLE_Msk) == 0)
            break;
        region++;
    }
    assert(region <= MPU_REGION_NUMBER15);

    // No access to the 32 bytes below the task's stack so a stack overflow faults
    // Overrides region 2
    MPU_Region_InitTypeDef stack_guard{};
    stack_guard.Enable           = MPU_REGION_ENABLE;
    stack_guard.Number           = region;
    stack_guard.BaseAddress      = reinterpret_cast<uint32_t>(guard);
    stack_guard.Size             = MPU_REGION_SIZE_32B;
    stack_guard.SubRegionDisable = 0x00;
    stack_guard.AccessPermission = MPU_REGION_NO_ACCESS;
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

    // Clear all MPU regions.
    for (uint32_t region = MPU_REGION_NUMBER0; region <= MPU_REGION_NUMBER7; region++)
    {
        ARM_MPU_ClrRegion(region);
    }

    // Attribute 0:
    // Normal, non-cacheable memory
    MPU_Attributes_InitTypeDef normal_not_cacheable{};
    normal_not_cacheable.Number     = MPU_ATTRIBUTES_NUMBER0;
    normal_not_cacheable.Attributes = INNER_OUTER(MPU_NOT_CACHEABLE);
    HAL_MPU_ConfigMemoryAttributes(&normal_not_cacheable);

    // Region 0:
    // SRAM1, SRAM2 and SRAM3 are normal, non-cacheable memory that cannot execute instructions
    // Covers 0x20000000-0x2009FFFF
    MPU_Region_InitTypeDef sram{};
    sram.Enable           = MPU_REGION_ENABLE;
    sram.Number           = MPU_REGION_NUMBER0;
    sram.BaseAddress      = 0x20000000;
    sram.LimitAddress     = 0x2009FFFF;
    sram.AttributesIndex  = MPU_ATTRIBUTES_NUMBER0;
    sram.AccessPermission = MPU_REGION_ALL_RW;
    sram.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
    sram.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;
    HAL_MPU_ConfigRegion(&sram);

    // Region 1:
    // OTP, read-only area, UID and calibration data are normal, non-cacheable, read-only memory that cannot execute
    // instructions Covers 0x08FFF000-0x08FFFFFF
    MPU_Region_InitTypeDef otp{};
    otp.Enable           = MPU_REGION_ENABLE;
    otp.Number           = MPU_REGION_NUMBER1;
    otp.BaseAddress      = 0x08FFF000;
    otp.LimitAddress     = 0x08FFFFFF;
    otp.AttributesIndex  = MPU_ATTRIBUTES_NUMBER0;
    otp.AccessPermission = MPU_REGION_ALL_RO;
    otp.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
    otp.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;
    HAL_MPU_ConfigRegion(&otp);

    // Region 2:
    // SRAM1, SRAM2 and SRAM3 can also be accessed from 0x0A000000, so this has the same rules as region 0
    // Covers 0x0A000000-0x0A09FFFF
    MPU_Region_InitTypeDef sram_alias{};
    sram_alias.Enable           = MPU_REGION_ENABLE;
    sram_alias.Number           = MPU_REGION_NUMBER2;
    sram_alias.BaseAddress      = 0x0A000000;
    sram_alias.LimitAddress     = 0x0A09FFFF;
    sram_alias.AttributesIndex  = MPU_ATTRIBUTES_NUMBER0;
    sram_alias.AccessPermission = MPU_REGION_ALL_RW;
    sram_alias.DisableExec      = MPU_INSTRUCTION_ACCESS_DISABLE;
    sram_alias.IsShareable      = MPU_ACCESS_NOT_SHAREABLE;
    HAL_MPU_ConfigRegion(&sram_alias);

    // HAL_MPU_Enable() is not used because it also enables MemManage, which would send MPU faults to its own handler.
    // With MemManage off, MPU faults trigger HardFault.
    // PRIVDEFENA allows addresses outside the regions behave as if the MPU were off.
    MPU->CTRL = MPU_CTRL_PRIVDEFENA_Msk | MPU_CTRL_ENABLE_Msk;

    // Make sure the MPU is on before the next instruction.
    // DSB waits for the write above to finish, ISB refetches the following instructions under the new settings.
    __DSB();
    __ISB();
}
#endif
} // namespace hw::mpu
