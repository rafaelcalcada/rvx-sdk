// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#ifndef __RVX_I2C_H
#define __RVX_I2C_H

#if __riscv_xlen != 32
#error "Unsupported XLEN"
#endif

#include "rvx_csr.h"
#include "rvx_macros.h"

/// @name Bit masks for I2C Status register.
/// @{
#define RVX_I2C_STATUS_RUN_MASK (1U << 0U) ///< I2C transaction-in-progress status bit.
#define RVX_I2C_STATUS_ACK_MASK (1U << 1U) ///< I2C acknowledge status bit.
#define RVX_I2C_STATUS_SDA_MASK (1U << 2U) ///< I2C SDA line status bit.
#define RVX_I2C_STATUS_SCL_MASK (1U << 3U) ///< I2C SCL line status bit.
/// @}

/// The I2C command.
typedef enum RvxI2cCommand
{
  RVX_I2C_COMMAND_NOP = 0,     ///< I2C No operation (NOP) command.
  RVX_I2C_COMMAND_START = 1,   ///< I2C Command start.
  RVX_I2C_COMMAND_RESTART = 2, ///< I2C Command restart.
  RVX_I2C_COMMAND_STOP = 3,    ///< I2C Command stop.
  RVX_I2C_COMMAND_DATA = 4     ///< I2C Command data.
} RvxI2cCommand;

/**
 * @brief Structure representing the I2C controller register block.
 *
 * The fields are laid out in the same order as the hardware registers, allowing direct access through a pointer.
 *
 * For example:
 *
 * ```c
 * RvxI2c *rvx_i2c0_base = (RvxI2c *)0x40004000U;
 * uint32_t status = rvx_i2c0_base->RVX_I2C_STATUS_REG; // Read the status register of I2C0.
 * ```
 */
typedef struct RVX_ALIGNED RvxI2c
{
  volatile uint32_t RVX_I2C_DIVIDER_REG; ///< RVX I2C Divider Register.
  volatile uint32_t RVX_I2C_DATA_REG;    ///< RVX I2C Data Register.
  volatile uint32_t RVX_I2C_COMMAND_REG; ///< RVX I2C Command Register.
  volatile uint32_t RVX_I2C_STATUS_REG;  ///< RVX I2C Status Register.
} RvxI2c;

/**
 * @brief Set the I2C clock divider directly.
 *
 * The nominal bus frequency equals the system clock frequency divided by `clock_divider`.
 *
 * @param[in] i2c I2C controller, such as `RVX_I2C0`.
 * @param[in] clock_divider Even divisor from 2 to 65534. Odd or out-of-range values leave the divider unchanged.
 * @pre Configure the clock while the bus is idle.
 *
 * @code
 * // 100 kHz with a 12 MHz system clock.
 * rvx_i2c_set_clock_divider(RVX_I2C0, 120U);
 * @endcode
 *
 * @see rvx_i2c_set_frequency
 */
static inline void rvx_i2c_set_clock_divider(RvxI2c *i2c, uint16_t clock_divider)
{
  if (clock_divider < 2U || clock_divider > 65534U || clock_divider % 2U != 0U)
    return;
  i2c->RVX_I2C_DIVIDER_REG = (clock_divider / 2U) - 1U;
}

/**
 * @brief Set the I2C clock to the closest available frequency.
 *
 * The SDK selects an even divider from 2 to 65534. Requests below the minimum
 * frequency select 65534. Divide the system clock frequency by the returned
 * divider to get the nominal bus frequency.
 *
 * @param[in] i2c I2C controller, such as `RVX_I2C0`.
 * @param[in] requested_frequency Desired frequency in Hz, from 1 to half the system clock frequency.
 * @return The selected divider, or zero if the clock frequency is unset or the request is out of range.
 * An invalid request leaves the previous divider unchanged.
 * @pre Call rvx_init() with the system clock frequency first. Configure the bus while idle in machine mode.
 * @note The selected frequency can exceed the request. Check the target device's clock limit.
 *
 * @code
 * uint16_t divider = rvx_i2c_set_frequency(RVX_I2C0, 100000U);
 * @endcode
 *
 * @see rvx_i2c_set_clock_divider, rvx_get_clock_frequency
 */
static inline uint16_t rvx_i2c_set_frequency(RvxI2c *i2c, uint32_t requested_frequency)
{
  uint32_t clock_frequency;
  RVX_CSR_READ(RVX_CSR_CLOCK_FREQUENCY_ADDR, clock_frequency);

  if (requested_frequency == 0U || requested_frequency > clock_frequency / 2U || clock_frequency == 0U)
    return 0U;

  uint32_t lower_divider = clock_frequency / requested_frequency;
  if (lower_divider < 2U)
  {
    rvx_i2c_set_clock_divider(i2c, 2U);
    return 2U;
  }
  if (lower_divider >= 65534U)
  {
    rvx_i2c_set_clock_divider(i2c, 65534U);
    return 65534U;
  }

  lower_divider -= lower_divider % 2U;
  const uint32_t upper_divider = lower_divider + 2U;
  const uint64_t lower_error_scaled =
      ((uint64_t)clock_frequency - (uint64_t)requested_frequency * lower_divider) * upper_divider;
  const uint64_t upper_error_scaled =
      ((uint64_t)requested_frequency * upper_divider - clock_frequency) * lower_divider;
  const uint16_t selected_divider =
      (uint16_t)(lower_error_scaled <= upper_error_scaled ? lower_divider : upper_divider);

  rvx_i2c_set_clock_divider(i2c, selected_divider);
  return selected_divider;
}

bool rvx_i2c_write(RvxI2c *i2c, uint8_t target_address, const uint8_t *tx_buffer, size_t tx_length);

bool rvx_i2c_read(RvxI2c *i2c, uint8_t target_address, uint8_t *rx_buffer, size_t rx_length);

bool rvx_i2c_write_read(RvxI2c *i2c, uint8_t target_address, const uint8_t *tx_buffer, size_t tx_length,
                        uint8_t *rx_buffer, size_t rx_length);

#endif // __RVX_I2C_H