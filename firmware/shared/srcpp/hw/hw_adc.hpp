#pragma once

#include "hw_utils.hpp"
#include "util_utils.hpp"
#include "util_limits.hpp"
#include <array>

#ifdef TARGET_EMBEDDED
#include "main.h"
#endif

namespace hw
{
template <size_t NUM_ADC_CHANNELS> class adcchip;

template <size_t NUM_ADC_CHANNELS> using RawAdcBuf = std::array<uint16_t, NUM_ADC_CHANNELS>;

class adc
{
    const volatile float &voltage_source;
    consteval explicit adc(const volatile float &in_voltage_source) : voltage_source(in_voltage_source){};

  public:
    [[nodiscard]] float getVoltage() const { return voltage_source; }
    template <size_t> friend class adcchip;
};

template <size_t NUM_ADC_CHANNELS> class adcchip
{
    static constexpr float SINGLE_ENDED_ADC_V_SCALE = 3.3f;
    static constexpr float DIFFERENTIAL_ADC_V_SCALE = 6.6f;
    float                  rawAdcValueToVoltage(const bool is_differential, const uint16_t raw_adc_value) const
    {
        uint16_t full_scale;
        switch (hadc.Init.Resolution)

        {
            case ADC_RESOLUTION_6B:
                full_scale = MAX_6_BITS_VALUE;
                break;
            case ADC_RESOLUTION_8B:
                full_scale = MAX_8_BITS_VALUE;
                break;
            case ADC_RESOLUTION_10B:
                full_scale = MAX_10_BITS_VALUE;
                break;
            case ADC_RESOLUTION_12B:
                full_scale = MAX_12_BITS_VALUE;
                break;
#ifdef ADC_RESOLUTION_14B
            case ADC_RESOLUTION_14B:
                full_scale = MAX_14_BITS_VALUE;
                break;
#endif
#ifdef ADC_RESOLUTION_16B
            case ADC_RESOLUTION_16B:
                full_scale = MAX_16_BITS_VALUE;
                break;
#endif
            default:
                full_scale = MAX_12_BITS_VALUE;
                break;
        }

        // Taken from the STM32 manual, the formula to convert the raw ADC
        // measurements to an absolute voltage value is as follows:
        //
        //                   V_SCALE (VDDA or 2VDDA) x ADC_DATAx
        //    V_CHANNELx = ---------------------------------------
        //                               FULL_SCALE
        // where:
        // - V_SCALE depends on whether the ADC is configured as a single ended or
        // differential input
        // - ADC_DATAx is the value measured by the ADC on channel x (right-aligned)
        // - FULL_SCALE is the maximum digital value of the ADC output. For example
        //   with 12-bit resolution, it will be 2^12 -1 = 4095 or with 8-bit
        //   resolution, 2^8 - 1 = 255.

        const float scale = (is_differential) ? DIFFERENTIAL_ADC_V_SCALE : SINGLE_ENDED_ADC_V_SCALE;

        // Offsets to the raw ADC value should be configured via cube for
        // differential ADC mode
        return scale * static_cast<float>(raw_adc_value) / static_cast<float>(full_scale);
    }

  private:
    ADC_HandleTypeDef                          &hadc;
    TIM_HandleTypeDef                          &htim;
    mutable std::array<float, NUM_ADC_CHANNELS> adc_voltages{};

#ifdef STM32H733xx
    // H7 has data cache so the DMA buffer must be passed in from a non-cacheable memory section
    RawAdcBuf<NUM_ADC_CHANNELS> &raw_adc_values;

  public:
    consteval explicit adcchip(
        ADC_HandleTypeDef           &in_hadc,
        TIM_HandleTypeDef           &in_htim,
        RawAdcBuf<NUM_ADC_CHANNELS> &dma_buffer)
      : hadc(in_hadc), htim(in_htim), raw_adc_values(dma_buffer){};
#else
    mutable RawAdcBuf<NUM_ADC_CHANNELS> raw_adc_values{};

  public:
    consteval explicit adcchip(ADC_HandleTypeDef &in_hadc, TIM_HandleTypeDef &in_htim) : hadc(in_hadc), htim(in_htim){};
#endif

    [[nodiscard]] result<void> init(const bool start_timer = true) const
    {
        raw_adc_values.fill(0);

#if defined(STM32H733xx)
        RETURN_IF_ERR_SILENT(hw::utils::convertHalStatus(
            HAL_ADCEx_Calibration_Start(&hadc, ADC_CALIB_OFFSET_LINEARITY, ADC_SINGLE_ENDED)));
#elif defined(STM32H562xx)
        RETURN_IF_ERR_SILENT(hw::utils::convertHalStatus(HAL_ADCEx_Calibration_Start(&hadc, ADC_SINGLE_ENDED)));
#endif

        RETURN_IF_ERR_SILENT(hw::utils::convertHalStatus(
            HAL_ADC_Start_DMA(&hadc, reinterpret_cast<uint32_t *>(raw_adc_values.data()), hadc.Init.NbrOfConversion)));

        if (start_timer)
            RETURN_IF_ERR_SILENT(hw::utils::convertHalStatus(HAL_TIM_Base_Start(&htim)));
        return {};
    }

    void update_callback() const
    {
        for (uint16_t ch = 0; ch < NUM_ADC_CHANNELS; ch++)
            adc_voltages[ch] = rawAdcValueToVoltage(false, raw_adc_values[ch]);
    }
    [[nodiscard]] consteval adc getChannel(uint32_t channel) const { return adc{ adc_voltages[channel] }; }
    [[nodiscard]] constexpr ADC_HandleTypeDef &gethadc() const { return hadc; }
};
} // namespace hw