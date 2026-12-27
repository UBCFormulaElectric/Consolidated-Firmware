#include "stm32h7xx.h"
#include <cstring>

// From the linker script
extern "C" [[gnu::weak]] uint32_t itcm_start, itcm_end, itcm_load_start;
extern "C" [[gnu::weak]] uint32_t dtcm_start, dtcm_end, dtcm_load_start;
extern "C" [[gnu::weak]] uint32_t dtcm_bss_start, dtcm_bss_end;

/**
 * Copy the app code that we specify in the linker script into TCM (Tightly Coupled Memory). This copy is done
 * at run time before we run main (thats what [[gnu::constructor(101)]] allows us to do).
 *
 * There are 2 kinds: ITCM (Instruction) and DTCM (Data)
 *
 * If you want entire files or libraries copied into TCM, modify the linker script. Else, place the ITCM
 * macro in front of a function to explicitly place it in TCM (aka if you just want to put one function
 * in a file in this region)
 *
 * We do this because it significantly speeds up execution of code, as instead of fetching instructions or data
 * from flash, we fetch it from TCM which does not have any wait states, plus the code is deterministically
 * placed into TCM at run time, so the instructions cannot be evicted like in an I-Cache (instruction cache).
 *
 * Example Usage:
 *
 * This is used for the control algorithm that runs on the VC as it is very computationally heavy and is the
 * majority of overhead on the VC. Enabling this halved the latency of the algorithm.
 *
 * Why can't we just use this for all of our code?
 *
 * We only have a limited amount of ITCM and DTCM, so we cannot hapazardly use it. It should only be used for
 * hot path code such as the control algorithm, interrupt service routines, commonly used drivers, or frequently
 * used data.
 *
 * Note: In our current architecture, only the H7 has TCM, so unless we get a new MCU along side the H7 that
 * has TCM, this file is only linked into the H7.
 */
static void copyRegion(uint32_t *dst_start, uint32_t *dst_end, uint32_t *src_start)
{
    if (dst_start == nullptr || dst_end == nullptr || src_start == nullptr)
        return;

    const auto size = reinterpret_cast<uintptr_t>(dst_end) - reinterpret_cast<uintptr_t>(dst_start);

    if (size == 0U)
        return;

    memcpy(dst_start, src_start, size);
}

static void zeroRegion(uint32_t *dst_start, uint32_t *dst_end)
{
    if (dst_start == nullptr || dst_end == nullptr)
        return;

    const auto size = reinterpret_cast<uintptr_t>(dst_end) - reinterpret_cast<uintptr_t>(dst_start);

    if (size == 0U)
        return;

    memset(dst_start, 0, size);
}

[[gnu::constructor(101)]] static void copyTcm()
{
    copyRegion(&itcm_start, &itcm_end, &itcm_load_start);
    copyRegion(&dtcm_start, &dtcm_end, &dtcm_load_start);
    zeroRegion(&dtcm_bss_start, &dtcm_bss_end);

    __DSB();
    __ISB();
}