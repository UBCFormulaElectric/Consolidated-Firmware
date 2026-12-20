#include "hw_can.hpp"
#include <util_errorCodes.hpp>
#undef NDEBUG // TODO remove this in favour of always_assert
#include <cassert>
#include <FreeRTOS.h>
#include <task.h>

#include "io_log.hpp"
#include "hw_utils.hpp"

#include "util_utils.hpp"
#include "util_limits.hpp"

#if defined(STM32H733xx)
#include "stm32h7xx_hal_fdcan.h"
#elif defined(STM32H562xx)
#include "stm32h5xx_hal_fdcan.h"
#endif

result<void> hw::fdcan::tx(FDCAN_TxHeaderTypeDef &tx_header, const CanMsg &msg) const
{
    for (uint32_t poll = 0; HAL_FDCAN_GetTxFifoFreeLevel(hfdcan) == 0U;)
    {
        // the polling is here because if the CAN mailbox is temporarily blocked, we don't want to incur the
        // overhead of context switching
        if (poll <= 1000)
        {
            poll++;
            continue;
        }
        assert(transmit_task == nullptr);
        assert(osKernelGetState() == taskSCHEDULER_RUNNING && !xPortIsInsideInterrupt());
        transmit_task             = xTaskGetCurrentTaskHandle();
        const uint32_t num_notifs = ulTaskNotifyTake(pdTRUE, 1000);
        UNUSED(num_notifs);
        transmit_task = nullptr;
    }
    return hw::utils::convertHalStatus(HAL_FDCAN_AddMessageToTxFifoQ(hfdcan, &tx_header, msg.data.data()));
}
void hw::fdcan::init(const bool should_start) const
{
    assert(!ready);
    // Start the FDCAN peripheral.
    if (should_start)
    {
        assert(start());
    }
    ready    = true;
    this->up = should_start;
}

result<void> hw::fdcan::start() const
{
    if (up)
        return {};
    // up == false
    // Configure a single filter bank that accepts any message.
    FDCAN_FilterTypeDef filter;
    filter.IdType       = FDCAN_EXTENDED_ID; // 29 bit ID
    filter.FilterIndex  = 0;
    filter.FilterType   = FDCAN_FILTER_MASK;
    filter.FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
    filter.FilterID1    = 0x00000000; // Standard CAN ID bits [28:0]
    filter.FilterID2    = 0x1FFFFFFF; // Mask bits for Extended CAN ID

// Fields only enabled for H7
#if defined(STM32H733xx)
    filter.IsCalibrationMsg = 0;
    filter.RxBufferIndex    = 0;
#endif

    const auto configure_filter_status = hw::utils::convertHalStatus(HAL_FDCAN_ConfigFilter(hfdcan, &filter));
    RETURN_IF_ERR_SILENT(configure_filter_status);

    // const auto global_filter_res = hw::utils::convertHalStatus(HAL_FDCAN_ConfigGlobalFilter(
    //     hfdcan,
    //     FDCAN_ACCEPT_IN_RX_FIFO0,   // non-matching standard frames → FIFO0
    //     FDCAN_ACCEPT_IN_RX_FIFO0,   // non-matching extended frames → FIFO0
    //     FDCAN_REJECT_REMOTE_STD,
    //     FDCAN_REJECT_REMOTE_EXT
    // ));
    // RETURN_IF_ERR_SILENT(global_filter_res);

    // Configure interrupt mode for CAN peripheral.
    const auto configure_notis_ok = hw::utils::convertHalStatus(HAL_FDCAN_ActivateNotification(
        hfdcan, FDCAN_IT_RX_FIFO0_NEW_MESSAGE | FDCAN_IT_RX_FIFO1_NEW_MESSAGE | FDCAN_IT_BUS_OFF | FDCAN_IT_TX_COMPLETE,
        FDCAN_TX_BUFFER0));
    RETURN_IF_ERR_SILENT(configure_notis_ok);

    const auto res = hw::utils::convertHalStatus(HAL_FDCAN_Start(hfdcan));
    up             = res.has_value();
    return res;
}

result<void> hw::fdcan::stop() const
{
    if (not up)
    {
        return {};
    }
    // up == true
    const auto res = hw::utils::convertHalStatus(HAL_FDCAN_Stop(hfdcan));
    up             = not res.has_value();
    return res;
}

void hw::fdcan::deinit() const
{
    assert(HAL_FDCAN_Stop(hfdcan) == HAL_OK);
    assert(HAL_FDCAN_DeInit(hfdcan) == HAL_OK);
    this->up = false;
}

bool hw::fdcan::is_up() const
{
    return up;
}

result<void> hw::fdcan::can_transmit(const CanMsg &msg) const
{
    assert(ready);
    FDCAN_TxHeaderTypeDef tx_header;
    tx_header.Identifier  = msg.std_id;
    tx_header.IdType      = (msg.std_id > MAX_11_BITS_VALUE) ? FDCAN_EXTENDED_ID : FDCAN_STANDARD_ID;
    tx_header.TxFrameType = FDCAN_DATA_FRAME;
#if defined(STM32H733xx)
    tx_header.DataLength = msg.dlc << 16; // Data length code needs to be shifted by 16 bits.
#elif defined(STM32H562xx)
    tx_header.DataLength = msg.dlc; // Data length code
#endif
    tx_header.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    tx_header.BitRateSwitch       = FDCAN_BRS_OFF;
    tx_header.FDFormat            = FDCAN_CLASSIC_CAN;
    tx_header.TxEventFifoControl  = FDCAN_NO_TX_EVENTS;
    tx_header.MessageMarker       = 0;
    return tx(tx_header, msg);
}

result<void> hw::fdcan::fdcan_transmit(const CanMsg &msg) const
{
    assert(ready);

    uint32_t dlc = 0;
    if (msg.dlc <= 8)
    {
#if defined(STM32H733xx)
        dlc = msg.dlc << 16; // Data length code needs to be shifted by 16 bits.
#elif defined(STM32H562xx)
        dlc = msg.dlc;
#endif
    }
    else if (msg.dlc <= 12)
    {
        dlc = FDCAN_DLC_BYTES_12;
    }
    else if (msg.dlc <= 16)
    {
        dlc = FDCAN_DLC_BYTES_16;
    }
    else if (msg.dlc <= 20)
    {
        dlc = FDCAN_DLC_BYTES_20;
    }
    else if (msg.dlc <= 24)
    {
        dlc = FDCAN_DLC_BYTES_24;
    }
    else if (msg.dlc <= 32)
    {
        dlc = FDCAN_DLC_BYTES_32;
    }
    else if (msg.dlc <= 48)
    {
        dlc = FDCAN_DLC_BYTES_48;
    }
    else
    {
        dlc = FDCAN_DLC_BYTES_64;
    }

    FDCAN_TxHeaderTypeDef tx_header;
    tx_header.Identifier          = msg.std_id;
    tx_header.IdType              = (msg.std_id > MAX_11_BITS_VALUE) ? FDCAN_EXTENDED_ID : FDCAN_STANDARD_ID;
    tx_header.TxFrameType         = FDCAN_DATA_FRAME;
    tx_header.DataLength          = dlc; // Data length code needs to be shifted by 16 bits.
    tx_header.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    tx_header.BitRateSwitch       = hfdcan->Init.FrameFormat == FDCAN_FRAME_FD_BRS ? FDCAN_BRS_ON : FDCAN_BRS_OFF;
    tx_header.FDFormat            = FDCAN_FD_CAN;
    tx_header.TxEventFifoControl  = FDCAN_NO_TX_EVENTS;
    tx_header.MessageMarker       = 0;
    return tx(tx_header, msg);
}

result<hw::CanMsg> hw::fdcan::receive(const uint32_t rx_fifo) const
{
    assert(ready);
    FDCAN_RxHeaderTypeDef header;

    CanMsg msg{};
    RETURN_IF_ERR(hw::utils::convertHalStatus(HAL_FDCAN_GetRxMessage(hfdcan, rx_fifo, &header, msg.data.data())));

    // Copy metadata from HAL's CAN message struct into our custom CAN
    // message struct
    msg.std_id = header.Identifier;
#if defined(STM32H733xx)
    msg.dlc = header.DataLength >> 16; // Data length code needs to be un-shifted by 16 bits.
#elif defined(STM32H562xx)
    msg.dlc = header.DataLength;
#endif

    return msg;
}

CFUNC void HAL_FDCAN_ErrorStatusCallback(FDCAN_HandleTypeDef *hfdcan, const uint32_t ErrorStatusITs)
{
    if ((ErrorStatusITs & FDCAN_IT_ERROR_PASSIVE) != RESET)
    {
        LOG_INFO("FDCAN is in error passive state!");
    }
    if ((ErrorStatusITs & FDCAN_IT_ERROR_WARNING) != RESET)
    {
        LOG_WARN("FDCAN is in error warning state!");
    }
    if ((ErrorStatusITs & FDCAN_IT_BUS_OFF) != RESET)
    {
        FDCAN_ProtocolStatusTypeDef protocolStatus;
        HAL_FDCAN_GetProtocolStatus(hfdcan, &protocolStatus);
        if (protocolStatus.BusOff)
        {
            LOG_ERROR("FDCAN is in BUS OFF state! LEC=%lu", protocolStatus.LastErrorCode);
            CLEAR_BIT(hfdcan->Instance->CCCR, FDCAN_CCCR_INIT);
        }
    }
}

static result<void> handleCallback(const FDCAN_HandleTypeDef *hfdcan, const uint8_t fifo)
{
    const hw::fdcan &handle = hw::fdcan_getHandle(hfdcan);

    const auto out = handle.receive(fifo);
    RETURN_IF_ERR_SILENT(out);

    handle.receive_callback(out.value());
    return {};
}

// Read every waiting message, not just one. The HAL clears the interrupt flag before calling us, so messages that
// arrived together only trigger one interrupt. Any left behind stay queued until the next message arrives, and the
// backlog never shrinks. The H5's FIFOs only hold 3 messages, so a backlog quickly leads to dropped messages.
static void drainRxFifo(FDCAN_HandleTypeDef *hfdcan, const uint8_t fifo)
{
    while (HAL_FDCAN_GetRxFifoFillLevel(hfdcan, fifo) > 0U)
    {
        if (not handleCallback(hfdcan, fifo))
        {
            break; // don't get stuck in the interrupt if a read fails
        }
    }
}

CFUNC void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, const uint32_t RxFifo0ITs)
{
    UNUSED(RxFifo0ITs);
    drainRxFifo(hfdcan, FDCAN_RX_FIFO0);
}

CFUNC void HAL_FDCAN_RxFifo1Callback(FDCAN_HandleTypeDef *hfdcan, const uint32_t RxFifo1ITs)
{
    UNUSED(RxFifo1ITs);
    drainRxFifo(hfdcan, FDCAN_RX_FIFO1);
}

CFUNC void HAL_FDCAN_TxBufferCompleteCallback(FDCAN_HandleTypeDef *hfdcan, const uint32_t BufferIndexes)
{
    UNUSED(BufferIndexes);
    const hw::fdcan &handle = hw::fdcan_getHandle(hfdcan);
    if (handle.transmit_task == nullptr)
    {
        return;
    }
    BaseType_t higherPriorityTaskWoken = pdFALSE;
    vTaskNotifyGiveFromISR(handle.transmit_task, &higherPriorityTaskWoken);
    portYIELD_FROM_ISR(higherPriorityTaskWoken);
}
