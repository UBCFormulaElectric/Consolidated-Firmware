#pragma once

#include "util_errorCodes.hpp"
#include "io_semaphore.hpp"

extern io::semaphore shared_lock;

namespace app::segments
{
namespace shared
{
    result<float> getPackVoltage();
}
} // namespace app::segments