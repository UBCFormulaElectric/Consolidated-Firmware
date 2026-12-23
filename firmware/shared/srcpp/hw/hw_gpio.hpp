#pragma once
#include "hw_hal.hpp"

namespace hw
{
class gpio
{
    GPIO_TypeDef *const port;
    const uint16_t      pin;
    const bool inverted;

  public:
    // note that this cannot be constexpr as GPIO_TypeDef is provided as a literal type by stupid ahh HAL
    explicit gpio(GPIO_TypeDef *const port_in, const uint16_t pin_in, const bool is_inverted = false ) : port(port_in), pin(pin_in), inverted(is_inverted) {}
    [[nodiscard]] uint16_t getPin() const { return pin; }

    [[nodiscard]] bool readPin() const { return (HAL_GPIO_ReadPin(port, pin) == GPIO_PIN_SET) != inverted; }
    void writePin(const bool value) const { HAL_GPIO_WritePin(port, pin, (value != inverted) ? GPIO_PIN_SET : GPIO_PIN_RESET); }
    bool togglePin() const
    {
        HAL_GPIO_TogglePin(port, pin);
        return readPin();
    }
};
} // namespace hw