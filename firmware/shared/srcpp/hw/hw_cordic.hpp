#pragma once

#include <cstdint>
#include <span>

#include "hw_hal.hpp"
#include "util_errorCodes.hpp"
#include "util_utils.hpp"

/**
 * STM32 CORDIC co-processor driver
 * Datasheet:
 * https://www.st.com/content/ccc/resource/training/technical/product_training/group1/67/7c/98/4f/37/38/4a/7f/STM32H7-Peripheral-Cordic_Coprocessor_CORDIC/files/STM32H7-Peripheral-Cordic_Coprocessor_CORDIC.pdf/_jcr_content/translations/en.STM32H7-Peripheral-Cordic_Coprocessor_CORDIC.pdf
 *
 * Hardware accelerates math operations such as:
 * Sine
 * Cosine
 * Phase
 * Modulus
 * Arctan
 * Hyperbolic Sine
 * Hyperbolic Cosine
 * Hyperbolic Arctan
 * Natural log
 * Square root
 *
 * Note: Uses Fixed Point arithmetic internally
 */

// TODO: Add Cordic status check

namespace hw::cordic
{
// 6 cycles (24 iterations) is the maximum useful precision for q1.31 results (AN5325), more only costs time.
inline constexpr uint32_t PRECISION = CORDIC_PRECISION_6CYCLES;
// CSR fields that are the same for every calculation: q1.31 (32-bit) in and out.
inline constexpr uint32_t CSR_FIXED_FIELDS = PRECISION | CORDIC_INSIZE_32BITS | CORDIC_OUTSIZE_32BITS;

// CSR value last written by calculate() and only rewritten when the function changes 0 is never a value calculate()
// writes so it forces the next write. This allows multiple operations and not just be restricted to sin or cosine
// for example. It must be one variable for the whole program so every file that calls calculate() sees the CSR value
// the others wrote.
DTCM_BSS inline uint32_t current_csr = 0U;

/**
 * Configures the CORDIC (precision, data sizes) through the HAL
 */
result<void> init();

/**
 * Runs one calculation with direct register access (CSR, WDATA, RDATA), no HAL calls. Inline so callers such as
 * io::math compile down to the register accesses. CSR is only written when the function, scale or number of
 * arguments changes.
 */
inline result<void> calculate(
    const uint32_t                 func,
    const uint32_t                 scale,
    const std::span<const int32_t> args,
    const std::span<int32_t>       results)
{
    if (args.empty() || args.size() > 2 || results.empty() || results.size() > 2)
    {
        return std::unexpected(ErrorCode::INVALID_ARGS);
    }

    const uint32_t csr = func | scale | (args.size() == 2 ? CORDIC_NBWRITE_2 : CORDIC_NBWRITE_1) |
                         (results.size() == 2 ? CORDIC_NBREAD_2 : CORDIC_NBREAD_1) | CSR_FIXED_FIELDS;

    if (csr != current_csr)
    {
        WRITE_REG(CORDIC->CSR, csr);
        current_csr = csr;
    }

    for (const int32_t arg : args)
    {
        WRITE_REG(CORDIC->WDATA, static_cast<uint32_t>(arg));
    }

    for (int32_t &res : results)
    {
        res = static_cast<int32_t>(READ_REG(CORDIC->RDATA));
    }

    return {};
}

inline result<int32_t> calculate(const uint32_t func, const uint32_t scale, const std::span<const int32_t> args)
{
    int32_t out = 0;

    if (const auto res = calculate(func, scale, args, std::span<int32_t, 1>{ &out, 1 }); !res)
    {
        return std::unexpected(res.error());
    }

    return out;
}
} // namespace hw::cordic
