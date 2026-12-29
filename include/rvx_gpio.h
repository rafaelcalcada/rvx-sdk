// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#ifndef __RVX_GPIO_H
#define __RVX_GPIO_H

#if __riscv_xlen != 32
#error "Unsupported XLEN"
#endif

#include "rvx_macros.h"

/// The direction (input/output) of a GPIO pin.
typedef enum RvxGpioPinDirection
{
  RVX_GPIO_INPUT = 0, ///< Pin direction: Input.
  RVX_GPIO_OUTPUT = 1 ///< Pin direction: Output.
} RvxGpioPinDirection;

/// The logic level (low/high) of a GPIO pin.
typedef enum RvxGpioPinLevel
{
  RVX_GPIO_LOW = 0, ///< Low logic level (boolean false).
  RVX_GPIO_HIGH = 1 ///< High logic level (boolean true).
} RvxGpioPinLevel;

/**
 * @brief Structure representing the GPIO controller register block.
 *
 * The fields of this structure are laid out in the same order as the hardware registers,
 * allowing direct access to them through a pointer.
 *
 * For example:
 *
 * ```c
 * RvxGpio *rvx_gpio0_base = (RvxGpio *)0x40002000U;
 * uint32_t pin_values = rvx_gpio_port_read(rvx_gpio0_base); // Read the current GPIO pin values.
 * ```
 */
typedef struct RVX_ALIGNED RvxGpio
{
  volatile uint32_t RVX_GPIO_READ_REG;          ///< RVX GPIO Read Register.
  volatile uint32_t RVX_GPIO_OUTPUT_ENABLE_REG; ///< RVX GPIO Output Enable Register.
  volatile uint32_t RVX_GPIO_OUTPUT_REG;        ///< RVX GPIO Output Register.
  volatile uint32_t RVX_GPIO_CLEAR_REG;         ///< RVX GPIO Clear Register.
  volatile uint32_t RVX_GPIO_SET_REG;           ///< RVX GPIO Set Register.
} RvxGpio;

/**
 * @brief Configure a GPIO pin as an input or output.
 *
 * Enabling the output drives the value already in the output latch.
 * The SDK reads and updates the port's output-enable register.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @param[in] pin_index Zero-based pin number from 0 to 31. Writes outside the configured GPIO width have no effect.
 * @param[in] pin_direction `RVX_GPIO_INPUT` or `RVX_GPIO_OUTPUT`. Other values leave the direction unchanged.
 * @note Coordinate changes to the direction register with interrupt handlers that modify the same port.
 *
 * @code
 * rvx_gpio_pin_direction(RVX_GPIO0, 0, RVX_GPIO_OUTPUT);
 * @endcode
 *
 * @see rvx_gpio_port_direction, rvx_gpio_pin_write
 */
static inline void rvx_gpio_pin_direction(RvxGpio *gpio, const uint8_t pin_index, RvxGpioPinDirection pin_direction)
{
  if (pin_index >= 32U)
    return;

  if (pin_direction == RVX_GPIO_OUTPUT)
  {
    RVX_SET_BIT(gpio->RVX_GPIO_OUTPUT_ENABLE_REG, pin_index);
  }
  else if (pin_direction == RVX_GPIO_INPUT)
  {
    RVX_CLR_BIT(gpio->RVX_GPIO_OUTPUT_ENABLE_REG, pin_index);
  }
}

/**
 * @brief Drive one GPIO output high.
 *
 * Only the selected latch changes. For an input, the new value takes effect
 * on the pin when software enables the output.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @param[in] pin_index Zero-based pin number from 0 to 31. Writes outside the configured GPIO width have no effect.
 *
 * @code
 * rvx_gpio_pin_direction(RVX_GPIO0, 0, RVX_GPIO_OUTPUT);
 * rvx_gpio_pin_set(RVX_GPIO0, 0);
 * @endcode
 *
 * @see rvx_gpio_pin_direction, rvx_gpio_pin_clear
 */
static inline void rvx_gpio_pin_set(RvxGpio *gpio, const uint8_t pin_index)
{
  if (pin_index >= 32U)
    return;

  gpio->RVX_GPIO_SET_REG = 0x1U << pin_index;
}

/**
 * @brief Drive one GPIO output low.
 *
 * Only the selected latch changes. For an input, the new value takes effect
 * on the pin when software enables the output.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @param[in] pin_index Zero-based pin number from 0 to 31. Writes outside the configured GPIO width have no effect.
 *
 * @code
 * rvx_gpio_pin_direction(RVX_GPIO0, 0, RVX_GPIO_OUTPUT);
 * rvx_gpio_pin_clear(RVX_GPIO0, 0);
 * @endcode
 *
 * @see rvx_gpio_pin_direction, rvx_gpio_pin_set
 */
static inline void rvx_gpio_pin_clear(RvxGpio *gpio, const uint8_t pin_index)
{
  if (pin_index >= 32U)
    return;

  gpio->RVX_GPIO_CLEAR_REG = 0x1U << pin_index;
}

/**
 * @brief Read one GPIO input or output.
 *
 * For inputs, the controller samples the external signal. For outputs, it reads the output latch.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @param[in] pin_index Zero-based pin number from 0 to 31.
 * @return `RVX_GPIO_HIGH` or `RVX_GPIO_LOW`. Unimplemented pins and indices above 31 read as `RVX_GPIO_LOW`.
 *
 * @code
 * RvxGpioPinLevel level = rvx_gpio_pin_read(RVX_GPIO0, 0);
 * @endcode
 *
 * @see rvx_gpio_port_read, rvx_gpio_pin_direction
 */
static inline RvxGpioPinLevel rvx_gpio_pin_read(RvxGpio *gpio, const uint8_t pin_index)
{
  if (pin_index >= 32U)
    return RVX_GPIO_LOW;

  return RVX_READ_BIT(gpio->RVX_GPIO_READ_REG, pin_index) ? RVX_GPIO_HIGH : RVX_GPIO_LOW;
}

/**
 * @brief Drive one GPIO output to the selected logic level.
 *
 * Only the selected latch changes. For an input, the new value takes effect
 * on the pin when software enables the output.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @param[in] pin_index Zero-based pin number from 0 to 31. Writes outside the configured GPIO width have no effect.
 * @param[in] pin_level `RVX_GPIO_LOW` or `RVX_GPIO_HIGH`. Other values leave the latch unchanged.
 *
 * @code
 * rvx_gpio_pin_direction(RVX_GPIO0, 0, RVX_GPIO_OUTPUT);
 * rvx_gpio_pin_write(RVX_GPIO0, 0, RVX_GPIO_HIGH);
 * @endcode
 *
 * @see rvx_gpio_pin_direction, rvx_gpio_pin_read
 */
static inline void rvx_gpio_pin_write(RvxGpio *gpio, const uint8_t pin_index, RvxGpioPinLevel pin_level)
{
  if (pin_index >= 32U)
    return;

  if (pin_level == RVX_GPIO_HIGH)
    gpio->RVX_GPIO_SET_REG = 0x1U << pin_index;
  else if (pin_level == RVX_GPIO_LOW)
    gpio->RVX_GPIO_CLEAR_REG = 0x1U << pin_index;
}

/**
 * @brief Set the direction of every GPIO pin in one write.
 *
 * Bit `n` controls pin `n`. Hardware ignores bits above the configured GPIO width.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @param[in] direction_mask One bit per pin. One selects output and zero selects input.
 *
 * @code
 * // Example for a four-pin port.
 * rvx_gpio_port_direction(RVX_GPIO0, 0x0CU);
 * @endcode
 *
 * @see rvx_gpio_pin_direction, rvx_gpio_port_read
 */
static inline void rvx_gpio_port_direction(RvxGpio *gpio, const uint32_t direction_mask)
{
  gpio->RVX_GPIO_OUTPUT_ENABLE_REG = direction_mask;
}

/**
 * @brief Set selected GPIO output latches high in one write.
 *
 * Bit `n` controls pin `n`. Hardware ignores bits above the configured GPIO width.
 * Latch changes on inputs take effect when the pins become outputs.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @param[in] bitmask One bit per pin. One sets the latch and zero leaves it unchanged.
 *
 * @code
 * // Example for a four-pin port.
 * rvx_gpio_port_direction(RVX_GPIO0, 0x0FU);
 * rvx_gpio_port_set(RVX_GPIO0, 0x06U);
 * @endcode
 *
 * @see rvx_gpio_port_clear, rvx_gpio_port_read
 */
static inline void rvx_gpio_port_set(RvxGpio *gpio, const uint32_t bitmask)
{
  gpio->RVX_GPIO_SET_REG = bitmask;
}

/**
 * @brief Clear selected GPIO output latches in one write.
 *
 * Bit `n` controls pin `n`. Hardware ignores bits above the configured GPIO width.
 * Latch changes on inputs take effect when the pins become outputs.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @param[in] bitmask One bit per pin. One clears the latch and zero leaves it unchanged.
 *
 * @code
 * // Example for a four-pin port.
 * rvx_gpio_port_direction(RVX_GPIO0, 0x0FU);
 * rvx_gpio_port_clear(RVX_GPIO0, 0x09U);
 * @endcode
 *
 * @see rvx_gpio_port_set, rvx_gpio_port_read
 */
static inline void rvx_gpio_port_clear(RvxGpio *gpio, const uint32_t bitmask)
{
  gpio->RVX_GPIO_CLEAR_REG = bitmask;
}

/**
 * @brief Read all GPIO levels in a single register access.
 *
 * Each input reports the external signal and each output reports its latch value.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @return Bit `n` is one for a high level on pin `n` and zero for low. Unimplemented pins read as zero.
 *
 * @code
 * uint32_t levels = rvx_gpio_port_read(RVX_GPIO0);
 * bool pin0_high = (levels & 1U) != 0U;
 * @endcode
 *
 * @see rvx_gpio_pin_read, rvx_gpio_port_direction
 */
static inline uint32_t rvx_gpio_port_read(RvxGpio *gpio)
{
  return gpio->RVX_GPIO_READ_REG;
}

/**
 * @brief Replace all GPIO output latch values in one write.
 *
 * Bit `n` controls pin `n`. Hardware ignores bits above the configured GPIO width.
 * Latch changes on inputs take effect when the pins become outputs.
 *
 * @param[in] gpio GPIO controller, such as `RVX_GPIO0`.
 * @param[in] level_mask One bit per pin. One selects high and zero selects low.
 *
 * @code
 * // Example for a four-pin port.
 * rvx_gpio_port_direction(RVX_GPIO0, 0x0FU);
 * rvx_gpio_port_write(RVX_GPIO0, 0x05U);
 * @endcode
 *
 * @see rvx_gpio_pin_write, rvx_gpio_port_read
 */
static inline void rvx_gpio_port_write(RvxGpio *gpio, const uint32_t level_mask)
{
  gpio->RVX_GPIO_OUTPUT_REG = level_mask;
}

#endif // __RVX_GPIO_H