#include "tasks.h"

#include "SEGGER_SYSVIEW.h"
#include "cmsis_os.h"
#include "hw/hw_cans.hpp"
#include "io_canQueues.hpp"
#include "io_log.hpp"
#include "hw_cans.hpp"
#include "io_canQueues.hpp"
#include "hw_hardFaultHandler.hpp"
#include "hw_rtosTaskHandler.hpp"
#include "hw_mpu.hpp"
#include "main.h"
#include <assert.h>
#include <cmsis_os2.h>
#include "io_canMsg.hpp"

[[noreturn]] static void tasks_default(void *args)
{
    forever
    {
        osDelay(osWaitForever);
    }
}

[[noreturn]] static void tasks_canRx(void *args)
{
    forever
    {
        const io::CanMsg msg = can_rx_queue.pop().value();
        UNUSED(msg);
    }
}

[[noreturn]] static void tasks_canTx(void *args)
{
    forever
    {
        const io::CanMsg msg = can_tx_queue.pop().value();
        LOG_IF_ERR(hw::can::fdcan1.can_transmit(hw::CanMsg{
            msg.std_id,
            msg.dlc,
            msg.data,
        }));
    }
}

static hw::rtos::StaticTask::StaticTaskStack<512> TaskCanRxStack;
static hw::rtos::StaticTask::StaticTaskStack<512> TaskCanTxStack;
static hw::rtos::StaticTask::StaticTaskStack<512> TaskDefaultStack;

static hw::rtos::StaticTask TaskCanRx(osPriorityBelowNormal, "TaskCanRx", tasks_canRx, TaskCanRxStack);
static hw::rtos::StaticTask TaskCanTx(osPriorityBelowNormal, "TaskCanTx", tasks_canTx, TaskCanTxStack);
static hw::rtos::StaticTask TaskDefault(osPriorityAboveNormal, "TaskDefault", tasks_default, TaskDefaultStack);

void tasks_preInit()
{
    hw_hardFaultHandler_init();
    hw::mpu::init();
}

[[noreturn]] void tasks_init()
{
    SEGGER_SYSVIEW_Conf();
    LOG_INFO("h7dev reset!");
    hw::can::fdcan1.init();
    hw::can::fdcan2.init();
    can_tx_queue.init();
    can_rx_queue.init();

    osKernelInitialize();
    TaskCanRx.start();
    TaskCanTx.start();
    TaskDefault.start();

    osKernelStart();
    forever{};
    // __HAL_DBGMCU_FREEZE_IWDG();
}