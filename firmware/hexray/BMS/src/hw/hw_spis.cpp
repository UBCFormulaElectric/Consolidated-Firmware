#include "hw_spis.hpp"
#include "hw_gpios.hpp"
#include "main.h"
#include "util_utils.hpp"

#include <cassert>

static constexpr uint32_t ADBMS_SPI_TIMEOUT_MS = 100;

DMA_BUFFER static hw::spi::DmaBuffers adbms_ls_dma;
DMA_BUFFER static hw::spi::DmaBuffers adbms_hs_dma;

static hw::spi::bus   isospi_bus(hspi4);
const hw::spi::device adbms_spi_ls(isospi_bus, spi_cs_ls, ADBMS_SPI_TIMEOUT_MS, &adbms_ls_dma);
const hw::spi::device adbms_spi_hs(isospi_bus, spi_cs_hs, ADBMS_SPI_TIMEOUT_MS, &adbms_hs_dma);

const hw::spi::bus &hw::spi::getBusFromHandle(const SPI_HandleTypeDef *handle)
{
    assert(handle == &isospi_bus.getHandle());
    return isospi_bus;
}
