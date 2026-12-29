// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#include "rvx_i2c.h"

static bool rvx_i2c_start(RvxI2c *i2c)
{
  if ((i2c->RVX_I2C_STATUS_REG & RVX_I2C_STATUS_SDA_MASK) == 0U)
    return false;
  if ((i2c->RVX_I2C_STATUS_REG & RVX_I2C_STATUS_SCL_MASK) == 0U)
    return false;
  if ((i2c->RVX_I2C_STATUS_REG & RVX_I2C_STATUS_RUN_MASK) != 0U)
    return false;
  i2c->RVX_I2C_COMMAND_REG = RVX_I2C_COMMAND_START;
  i2c->RVX_I2C_STATUS_REG = RVX_I2C_STATUS_RUN_MASK;
  while (i2c->RVX_I2C_STATUS_REG & RVX_I2C_STATUS_RUN_MASK)
    ;
  return true;
}

static void rvx_i2c_repeated_start(RvxI2c *i2c)
{
  i2c->RVX_I2C_COMMAND_REG = RVX_I2C_COMMAND_RESTART;
  i2c->RVX_I2C_STATUS_REG = RVX_I2C_STATUS_RUN_MASK;
  while (i2c->RVX_I2C_STATUS_REG & RVX_I2C_STATUS_RUN_MASK)
    ;
}

static void rvx_i2c_stop(RvxI2c *i2c)
{
  i2c->RVX_I2C_COMMAND_REG = RVX_I2C_COMMAND_STOP;
  i2c->RVX_I2C_STATUS_REG = RVX_I2C_STATUS_RUN_MASK;
  while (i2c->RVX_I2C_STATUS_REG & RVX_I2C_STATUS_RUN_MASK)
    ;
}

static bool rvx_i2c_write_byte(RvxI2c *i2c, const uint8_t tx_data)
{
  i2c->RVX_I2C_DATA_REG = tx_data;
  i2c->RVX_I2C_COMMAND_REG = RVX_I2C_COMMAND_DATA;
  i2c->RVX_I2C_STATUS_REG = RVX_I2C_STATUS_ACK_MASK | RVX_I2C_STATUS_RUN_MASK;
  while (i2c->RVX_I2C_STATUS_REG & RVX_I2C_STATUS_RUN_MASK)
    ;
  return (i2c->RVX_I2C_STATUS_REG & RVX_I2C_STATUS_ACK_MASK) == 0U;
}

static uint8_t rvx_i2c_read_byte(RvxI2c *i2c, bool send_ack)
{
  i2c->RVX_I2C_DATA_REG = 0xffU;
  i2c->RVX_I2C_COMMAND_REG = RVX_I2C_COMMAND_DATA;
  i2c->RVX_I2C_STATUS_REG = (send_ack ? 0U : RVX_I2C_STATUS_ACK_MASK) | RVX_I2C_STATUS_RUN_MASK;
  while (i2c->RVX_I2C_STATUS_REG & RVX_I2C_STATUS_RUN_MASK)
    ;
  return (uint8_t)i2c->RVX_I2C_DATA_REG;
}

/**
 * @brief Write a buffer to an I2C device.
 *
 * Send START, the write address and the data bytes, then STOP.
 * A busy controller or low SDA or SCL line prevents START. If the device
 * does not acknowledge the address or a data byte, the driver sends STOP.
 *
 * @param[in] i2c I2C controller, such as `RVX_I2C0`.
 * @param[in] target_address Seven-bit device address without the read/write bit.
 * @param[in] tx_buffer Buffer containing the bytes to send.
 * @param[in] tx_length Number of bytes to send. Zero skips the data bytes.
 * @retval true The transaction completed successfully.
 * @retval false The bus was busy or the target failed to acknowledge.
 * @pre Configure the bus frequency and connect pull-ups to SDA and SCL.
 * @warning The driver polls each command without a timeout. Clock stretching can block the caller indefinitely.
 *
 * @code
 * const uint8_t bytes[] = {0x01, 0x02, 0x03};
 * bool ok = rvx_i2c_write(RVX_I2C0, 0x52, bytes, sizeof(bytes));
 * @endcode
 *
 * @see rvx_i2c_set_frequency, rvx_i2c_read
 */
bool rvx_i2c_write(RvxI2c *i2c, uint8_t target_address, const uint8_t *tx_buffer, size_t tx_length)
{
  if (!rvx_i2c_start(i2c))
    return false;
  if (!rvx_i2c_write_byte(i2c, (uint8_t)(target_address << 1)))
  {
    rvx_i2c_stop(i2c);
    return false;
  }
  for (size_t i = 0; i < tx_length; i++)
  {
    if (!rvx_i2c_write_byte(i2c, tx_buffer[i]))
    {
      rvx_i2c_stop(i2c);
      return false;
    }
  }
  rvx_i2c_stop(i2c);
  return true;
}

/**
 * @brief Read a buffer from an I2C device.
 *
 * Send START and the read address. Acknowledge each byte except the last, then send STOP.
 * A busy controller or low SDA or SCL line prevents START. If the device
 * does not acknowledge the address, the driver sends STOP.
 *
 * @param[in] i2c I2C controller, such as `RVX_I2C0`.
 * @param[in] target_address Seven-bit device address without the read/write bit.
 * @param[out] rx_buffer Destination with space for at least `rx_length` bytes.
 * @param[in] rx_length Number of bytes to receive. Zero skips the data bytes.
 * @retval true The transaction completed successfully.
 * @retval false The bus was busy or the target failed to acknowledge.
 * @pre Configure the bus frequency and connect pull-ups to SDA and SCL.
 * @warning The driver polls each command without a timeout. Clock stretching can block the caller indefinitely.
 *
 * @code
 * uint8_t bytes[3];
 * bool ok = rvx_i2c_read(RVX_I2C0, 0x52, bytes, sizeof(bytes));
 * @endcode
 *
 * @see rvx_i2c_set_frequency, rvx_i2c_write
 */
bool rvx_i2c_read(RvxI2c *i2c, uint8_t target_address, uint8_t *rx_buffer, size_t rx_length)
{
  if (!rvx_i2c_start(i2c))
    return false;
  if (!rvx_i2c_write_byte(i2c, (uint8_t)((target_address << 1) | 1U)))
  {
    rvx_i2c_stop(i2c);
    return false;
  }
  for (size_t i = 0; i < rx_length; i++)
  {
    rx_buffer[i] = rvx_i2c_read_byte(i2c, i < rx_length - 1U);
  }
  rvx_i2c_stop(i2c);
  return true;
}

/**
 * @brief Write to an I2C device and read back data in one transaction.
 *
 * Send the write address and data, then issue a repeated START without releasing the bus.
 * Send the read address, receive the data and end the transfer with STOP.
 * The controller acknowledges all received bytes except the last.
 * A busy controller or low SDA or SCL line prevents START. If the device
 * does not acknowledge either address or a transmitted data byte, the driver sends STOP.
 *
 * @param[in] i2c I2C controller, such as `RVX_I2C0`.
 * @param[in] target_address Seven-bit device address without the read/write bit.
 * @param[in] tx_buffer Buffer containing the bytes to send.
 * @param[in] tx_length Number of bytes to send. Zero skips the data bytes.
 * @param[out] rx_buffer Destination with space for at least `rx_length` bytes.
 * @param[in] rx_length Number of bytes to receive. Zero skips the data bytes.
 * @retval true The transaction completed successfully.
 * @retval false The bus was busy or the target failed to acknowledge.
 * @pre Configure the bus frequency and connect pull-ups to SDA and SCL.
 * @warning The driver polls each command without a timeout. Clock stretching can block the caller indefinitely.
 *
 * @code
 * // After rvx_init(), read the BME280 chip ID register at 100 kHz.
 * rvx_i2c_set_frequency(RVX_I2C0, 100000U);
 * const uint8_t reg = 0xD0;
 * uint8_t id;
 * bool ok = rvx_i2c_write_read(RVX_I2C0, 0x76, &reg, 1, &id, 1);
 * @endcode
 *
 * @see rvx_i2c_set_frequency, rvx_i2c_read, rvx_i2c_write
 */
bool rvx_i2c_write_read(RvxI2c *i2c, uint8_t target_address, const uint8_t *tx_buffer, size_t tx_length,
                        uint8_t *rx_buffer, size_t rx_length)
{
  if (!rvx_i2c_start(i2c))
    return false;
  if (!rvx_i2c_write_byte(i2c, (uint8_t)(target_address << 1)))
  {
    rvx_i2c_stop(i2c);
    return false;
  }
  for (size_t i = 0; i < tx_length; i++)
  {
    if (!rvx_i2c_write_byte(i2c, tx_buffer[i]))
    {
      rvx_i2c_stop(i2c);
      return false;
    }
  }
  rvx_i2c_repeated_start(i2c);
  if (!rvx_i2c_write_byte(i2c, (uint8_t)((target_address << 1) | 1U)))
  {
    rvx_i2c_stop(i2c);
    return false;
  }
  for (size_t i = 0; i < rx_length; i++)
  {
    rx_buffer[i] = rvx_i2c_read_byte(i2c, i < rx_length - 1U);
  }
  rvx_i2c_stop(i2c);
  return true;
}
