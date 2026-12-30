#include "hw_hardFaultHandler.hpp"
#include "hw_hal.hpp"
#include "hw_utils.hpp"

#if defined(STM32H733xx) || defined(STM32H562xx)
#include "FreeRTOS.h"
#include "task.h"
extern "C" [[noreturn]] void vApplicationStackOverflowHook(TaskHandle_t xTask, signed char *pcTaskName);

static void checkStackOverflow()
{
    // Before the scheduler starts no task is running so there cannot be a task stack overflow.
    if (xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED)
        return;

    // Get info of task that has faulted
    TaskStatus_t status;
    vTaskGetInfo(nullptr, &status, pdFALSE, eRunning);

#ifdef STM32H733xx
    // For H7 each task has a 32-byte MPU guard right below its stack.
    const uint32_t psp        = __get_PSP();
    const uint32_t stack_base = reinterpret_cast<uint32_t>(status.pxStackBase);
    const bool     overflow =
        // An interrupt or fault happened and the CPU's context save didn't fit on the task's
        // stack, so it hit the guard (MSTKERR or MLSPERR).
        // These faults don't record an address, so instead check that PSP went below the bottom of the stack.
        ((SCB->CFSR & (SCB_CFSR_MSTKERR_Msk | SCB_CFSR_MLSPERR_Msk)) != 0 && psp < stack_base) ||
        // Task's code touched the guard. MMFAR holds the blocked address (valid when MMARVALID is set),
        // so check that it's inside this task's guard.
        ((SCB->CFSR & SCB_CFSR_MMARVALID_Msk) != 0 && SCB->MMFAR >= stack_base - 32 && SCB->MMFAR < stack_base);
#else
    // For H5 we see if stack pointer went below task's PSPLIM by checking STKOF bit
    const bool overflow = (SCB->CFSR & SCB_CFSR_STKOF_Msk) != 0;
#endif
    if (overflow)
        vApplicationStackOverflowHook(
            status.xHandle, reinterpret_cast<signed char *>(const_cast<char *>(status.pcTaskName)));
}
#endif

void hw_hardFaultHandler_init()
{
    // Div-by-zero exception is disabled by default and must be enabled manually
    SCB->CCR = SCB->CCR | SCB_CCR_DIV_0_TRP_Msk;
}

// TODO (Issue: #400): Remove #pragma when we are using the variables to
// transmit the data over CAN
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"

void hw_hardFaultHandler_logInfo(uint32_t *fault_stack)
{
    // Registers pushed onto the stack frame before entering hard fault handler
    volatile uint32_t stacked_r0;
    volatile uint32_t stacked_r1;
    volatile uint32_t stacked_r2;
    volatile uint32_t stacked_r3;
    volatile uint32_t stacked_r12;
    volatile uint32_t stacked_lr;  // Link register
    volatile uint32_t stacked_pc;  // Program counter
    volatile uint32_t stacked_psr; // Program status register

    // Fault exception registers with information about the exception
    volatile uint32_t cfsr;
    volatile uint32_t hfsr;
    volatile uint32_t afsr;
    volatile uint32_t bfar;  // Only valid if BFARVALID is set
    volatile uint32_t mmfar; // Only valid if MMARVALID is set

    // The register values are read from the stack based on the order in which
    // registers are pushed onto the stack frame upon entering an exception
    stacked_r0  = fault_stack[0];
    stacked_r1  = fault_stack[1];
    stacked_r2  = fault_stack[2];
    stacked_r3  = fault_stack[3];
    stacked_r12 = fault_stack[4];
    stacked_lr  = fault_stack[5];
    stacked_pc  = fault_stack[6];
    stacked_psr = fault_stack[7];

    cfsr  = SCB->CFSR;
    hfsr  = SCB->HFSR;
    afsr  = SCB->AFSR;
    bfar  = SCB->BFAR;
    mmfar = SCB->MMFAR;

#if defined(STM32H733xx) || defined(STM32H562xx)
    checkStackOverflow();
#endif

    BREAK_IF_DEBUGGER_CONNECTED();

    for (;;)
    {
    };
}
#pragma GCC diagnostic pop
