#include "hw_spis.hpp"
#include "hw_gpios.hpp"
#include "main.h"
#include "util_utils.hpp"

#include <cassert>

static constexpr uint32_t ADBMS_SPI_TIMEOUT_MS = 100;

DMA_BUFFER static uint8_t adbms_ls_tx[256];
DMA_BUFFER static uint8_t adbms_ls_rx[256];
DMA_BUFFER static uint8_t adbms_hs_tx[256];
DMA_BUFFER static uint8_t adbms_hs_rx[256];

static hw::spi::bus   isospi_bus(hspi4);
const hw::spi::device adbms_spi_ls(isospi_bus, spi_cs_ls, ADBMS_SPI_TIMEOUT_MS, adbms_ls_tx, adbms_ls_rx);
const hw::spi::device adbms_spi_hs(isospi_bus, spi_cs_hs, ADBMS_SPI_TIMEOUT_MS, adbms_hs_tx, adbms_hs_rx);

const hw::spi::bus &hw::spi::getBusFromHandle(const SPI_HandleTypeDef *handle)
{
    assert(handle == &isospi_bus.getHandle());
    return isospi_bus;
}
