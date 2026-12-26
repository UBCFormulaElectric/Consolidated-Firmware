#pragma once 
#include <span>
#include <cstdint>


namespace hw::mpu {
#if defined(STM32H733xx)
    void init(std::span<volatile uint32_t *const> stack_guards);
#elif defined(STM32H562xx)
    void init();
#endif
}