#pragma once

extern "C"
{
#include "main.h"
#ifndef HAL_SPI_MODULE_ENABLED
#error "HAL_SPI_MODULE_ENABLED must be defined and set to 1"
#endif
}

#include <span>
#include "FreeRTOS.h"
#include "task.h"
#include "util_errorCodes.hpp"
#include "hw_gpio.hpp"
#include <optional>

namespace hw::spi
{
class device;

class bus
{
  public:
    constexpr explicit bus(SPI_HandleTypeDef &handle_in) : handle(handle_in) {}
    SPI_HandleTypeDef &handle;

    /**
     * @brief Deinitialize the SPI bus.
     */
    void deinit() const;

    /**
     * @brief Notify the task waiting on an SPI transaction from an ISR context.
     */
    void onTransactionCompleteFromISR() const;

    SPI_HandleTypeDef &getHandle() const { return handle; }

  private:
    friend class device;

    mutable TaskHandle_t taskInProgress{ nullptr }; // Task currently performing a transaction.
};

class device
{
  public:
#ifdef STM32H733xx
    // H7 has data cache so the DMA buffers must be passed in from a non-cacheable memory section
    // Leave a buffer empty if the device does not use DMA in that direction
    constexpr device(
        const bus                 &bus_in,
        const std::optional<gpio> &nss_in,
        const uint32_t             timeoutMs_in,
        const std::span<uint8_t>   tx_dma_buffer_in = {},
        const std::span<uint8_t>   rx_dma_buffer_in = {})
      : parent_bus(bus_in),
        nss(nss_in),
        timeoutMs(timeoutMs_in),
        tx_dma_buffer(tx_dma_buffer_in),
        rx_dma_buffer(rx_dma_buffer_in)
#else
    constexpr device(const bus &bus_in, const std::optional<gpio> &nss_in, const uint32_t timeoutMs_in)
      : parent_bus(bus_in),
        nss(nss_in),
        timeoutMs(timeoutMs_in),
        tx_dma_buffer(own_tx_dma_buffer),
        rx_dma_buffer(own_rx_dma_buffer)
#endif
    {
        if (nss.has_value())
        {
            nss.value().writePin(true); // Ensure NSS is high (inactive) by default.
        }
    }

    /**
     * @brief Transmit data to the SPI device.
     * @param tx Buffer containing the data to transmit.
     * @return EXIT_CODE_OK if transmission succeeded, otherwise an error code.
     */
    [[nodiscard]] result<void> transmit(std::span<const uint8_t> tx) const;

    /**
     * @brief Receive data from the SPI device.
     * @param rx Buffer to store received data.
     * @return EXIT_CODE_OK if reception succeeded, otherwise an error code.
     */
    [[nodiscard]] result<void> receive(std::span<uint8_t> rx) const;

    /**
     * @brief Transmit and then receive data over SPI while keeping NSS asserted.
     *
     * @param tx Buffer containing data to transmit first.
     * @param rx Buffer to store received data after transmission.
     * @return EXIT_CODE_OK if the operation succeeded, otherwise an error code.
     */
    [[nodiscard]] result<void> transmitThenReceive(std::span<const uint8_t> tx, std::span<uint8_t> rx) const;

    /**
     * @brief Transmit data over SPI using DMA.
     * @param tx Buffer to transmit. Must fit in the TX DMA buffer.
     * @return EXIT_CODE_OK on success, INVALID_ARGS if tx does not fit in the TX DMA buffer, BUSY if another
     *         transfer is in flight, TIMEOUT if the transfer does not complete within timeoutMs,
     *         ERROR on hardware fault.
     */
    [[nodiscard]] result<void> transmitDma(std::span<const uint8_t> tx) const;

    /**
     * @brief Receive data over SPI using DMA.
     * @param rx Buffer to fill. Must fit in the RX DMA buffer.
     * @return EXIT_CODE_OK on success, INVALID_ARGS if rx does not fit in the RX DMA buffer, BUSY if another
     *         transfer is in flight, TIMEOUT if the transfer does not complete within timeoutMs,
     *         ERROR on hardware fault.
     */
    [[nodiscard]] result<void> receiveDma(std::span<uint8_t> rx) const;

    /**
     * @brief Transmit then receive over SPI using DMA, while keeping NSS asserted.
     * @param tx Command bytes to transmit first.
     * @param rx Buffer for the response. tx.size() + rx.size() must fit in both DMA buffers.
     * @return EXIT_CODE_OK on success, INVALID_ARGS if the combined size does not fit in both DMA buffers, BUSY if
     *         another transfer is in flight, TIMEOUT if the transfer does not complete within timeoutMs,
     *         ERROR on fault.
     */
    [[nodiscard]] result<void> transmitThenReceiveDma(std::span<const uint8_t> tx, std::span<uint8_t> rx) const;

  private:
    const bus                &parent_bus;
    const std::optional<gpio> nss;
    uint32_t                  timeoutMs;
#ifndef STM32H733xx
    mutable uint8_t own_tx_dma_buffer[256]{};
    mutable uint8_t own_rx_dma_buffer[256]{};
#endif
    std::span<uint8_t> tx_dma_buffer; // Empty on H7 if the device does not transmit with DMA
    std::span<uint8_t> rx_dma_buffer; // Empty on H7 if the device does not receive with DMA

    void enableNss() const;
    void disableNss() const;

    /**
     * @brief Block the calling task until the current SPI transfer completes.
     * @return EXIT_CODE_OK on a successful notification, TIMEOUT if the wait times out (transfer is also
     *         aborted), ERROR if the wake came from HAL_SPI_ErrorCallback.
     */
    [[nodiscard]] result<void> waitForNotification() const;
};

/**
 * @brief Retrieve the SpiBus instance associated with a given HAL SPI handle.
 * @param handle Pointer to the HAL SPI handle.
 * @return Reference to the associated SpiBus object.
 */
[[nodiscard]] const bus &getBusFromHandle(const SPI_HandleTypeDef *handle);

} // namespace hw::spi
