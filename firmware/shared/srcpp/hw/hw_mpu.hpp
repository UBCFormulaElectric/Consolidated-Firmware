#pragma once
#include <cstdint>

namespace hw::mpu
{
void init();
void addStackGuard(uint32_t *guard);
} // namespace hw::mpu
