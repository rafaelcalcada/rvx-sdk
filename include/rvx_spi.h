// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#ifndef __RVX_SPI_H
#define __RVX_SPI_H

#if __riscv_xlen != 32
#error "Unsupported XLEN"
#endif

#include "rvx_csr.h"
#include "rvx_macros.h"

#define RVX_SPI_STATUS_BUSY_MASK 0x1U ///< SPI transfer-in-progress status bit.

/// The SPI clock polarity and phase configuration.
typedef enum RvxSpiMode
{
  RVX_SPI_MODE_0 = 0, ///< SPI Mode 0 (CPOL = 0 / CPHA = 0).
  RVX_SPI_MODE_1 = 1, ///< SPI Mode 1 (CPOL = 0 / CPHA = 1).
  RVX_SPI_MODE_2 = 2, ///< SPI Mode 2 (CPOL = 1 / CPHA = 0).
  RVX_SPI_MODE_3 = 3  ///< SPI Mode 3 (CPOL = 1 / CPHA = 1).
} RvxSpiMode;

/**
 * @brief Structure representing the SPI controller register block.
 *
 * The fields of this structure are laid out in the same order as the hardware registers,
 * allowing direct access to them through a pointer.
 *
 * For example:
 *
 * ```c
 * RvxSpi *rvx_spi0_base = (RvxSpi *)0x40003000U;
 * uint32_t spi_status = rvx_spi0_base->RVX_SPI_STATUS_REG; // Read the status register of SPI0.
 * ```
 */
typedef struct RVX_ALIGNED RvxSpi
{
  volatile uint32_t RVX_SPI_MODE_REG;        ///< RVX SPI Mode Register.
  volatile uint32_t RVX_SPI_CHIP_SELECT_REG; ///< RVX SPI Chip Select Register.
  volatile uint32_t RVX_SPI_DIVIDER_REG;     ///< RVX SPI Clock Divider Register.
  volatile uint32_t RVX_SPI_WRITE_REG;       ///< RVX SPI Write Register.
  volatile uint32_t RVX_SPI_READ_REG;        ///< RVX SPI Read Register.
  volatile uint32_t RVX_SPI_STATUS_REG;      ///< RVX SPI Status Register.
} RvxSpi;

/**
 * @brief Select the SPI clock polarity and phase.
 *
 * The mode number encodes CPOL in bit 1 and CPHA in bit 0. Mode 0 is the reset default.
 *
 * @param[in] spi SPI controller, such as `RVX_SPI0`.
 * @param[in] spi_mode Device clock mode, from `RVX_SPI_MODE_0` through `RVX_SPI_MODE_3`.
 * @pre Change the mode while idle with the target deselected.
 *
 * @code
 * // CPOL = 0, CPHA = 1.
 * rvx_spi_set_mode(RVX_SPI0, RVX_SPI_MODE_1);
 * @endcode
 *
 * @see rvx_spi_set_frequency, rvx_spi_assert_cs
 */
static inline void rvx_spi_set_mode(RvxSpi *spi, RvxSpiMode spi_mode)
{
  spi->RVX_SPI_MODE_REG = spi_mode;
}

/**
 * @brief Set the SPI clock divider directly.
 *
 * The nominal bus frequency equals the system clock frequency divided by `clock_divider`.
 *
 * @param[in] spi SPI controller, such as `RVX_SPI0`.
 * @param[in] clock_divider Even divisor from 2 to 65534. Odd or out-of-range values leave the divider unchanged.
 * @pre Configure the clock while the bus is idle.
 *
 * @code
 * // 1 MHz with a 12 MHz system clock.
 * rvx_spi_set_clock_divider(RVX_SPI0, 12U);
 * @endcode
 *
 * @see rvx_spi_set_frequency
 */
static inline void rvx_spi_set_clock_divider(RvxSpi *spi, uint16_t clock_divider)
{
  if (clock_divider < 2U || clock_divider > 65534U || clock_divider % 2U != 0U)
    return;
  spi->RVX_SPI_DIVIDER_REG = (clock_divider / 2U) - 1U;
}

/**
 * @brief Set the SPI clock to the closest available frequency.
 *
 * The SDK selects an even divider from 2 to 65534. Requests below the minimum
 * frequency select 65534. Divide the system clock frequency by the returned
 * divider to get the nominal bus frequency.
 *
 * @param[in] spi SPI controller, such as `RVX_SPI0`.
 * @param[in] requested_frequency Desired frequency in Hz, from 1 to half the system clock frequency.
 * @return The selected divider, or zero if the clock frequency is unset or the request is out of range.
 * An invalid request leaves the previous divider unchanged.
 * @pre Call rvx_init() with the system clock frequency first. Configure the bus while idle in machine mode.
 * @note The selected frequency can exceed the request. Check the target device's clock limit.
 *
 * @code
 * uint16_t divider = rvx_spi_set_frequency(RVX_SPI0, 1000000U);
 * @endcode
 *
 * @see rvx_spi_set_clock_divider, rvx_get_clock_frequency
 */
static inline uint16_t rvx_spi_set_frequency(RvxSpi *spi, uint32_t requested_frequency)
{
  uint32_t clock_frequency;
  RVX_CSR_READ(RVX_CSR_CLOCK_FREQUENCY_ADDR, clock_frequency);

  if (requested_frequency == 0U || requested_frequency > clock_frequency / 2U || clock_frequency == 0U)
    return 0U;

  uint32_t lower_divider = clock_frequency / requested_frequency;
  if (lower_divider < 2U)
  {
    rvx_spi_set_clock_divider(spi, 2U);
    return 2U;
  }
  if (lower_divider >= 65534U)
  {
    rvx_spi_set_clock_divider(spi, 65534U);
    return 65534U;
  }

  lower_divider -= lower_divider % 2U;
  const uint32_t upper_divider = lower_divider + 2U;
  const uint64_t lower_error_scaled = (uint64_t)(clock_frequency - requested_frequency * lower_divider) * upper_divider;
  const uint64_t upper_error_scaled = ((uint64_t)requested_frequency * upper_divider - clock_frequency) * lower_divider;
  const uint16_t selected_divider =
      (uint16_t)(lower_error_scaled <= upper_error_scaled ? lower_divider : upper_divider);

  rvx_spi_set_clock_divider(spi, selected_divider);
  return selected_divider;
}

/**
 * @brief Check whether the SPI controller can start a transfer.
 *
 * @param[in] spi SPI controller, such as `RVX_SPI0`.
 * @return `true` when idle, or `false` while a transfer is starting or in progress.
 *
 * @code
 * // With the device selected, wait for the previous byte to finish.
 * while (!rvx_spi_ready(RVX_SPI0))
 *   ;
 * rvx_spi_write(RVX_SPI0, 0x55U);
 * @endcode
 *
 * @see rvx_spi_write, rvx_spi_read
 */
static inline bool rvx_spi_ready(RvxSpi *spi)
{
  return (spi->RVX_SPI_STATUS_REG & RVX_SPI_STATUS_BUSY_MASK) == 0U;
}

/**
 * @brief Drive the SPI controller's active-low chip select line low.
 *
 * The line stays low across transfers until software deasserts it.
 *
 * @param[in] spi SPI controller, such as `RVX_SPI0`.
 * @note Use GPIO outputs for additional devices on the bus. Select only one device at a time.
 *
 * @code
 * rvx_spi_assert_cs(RVX_SPI0);
 * uint8_t data = rvx_spi_transfer(RVX_SPI0, 0xAB);
 * rvx_spi_deassert_cs(RVX_SPI0);
 * @endcode
 *
 * @see rvx_spi_deassert_cs, rvx_spi_transfer
 */
static inline void rvx_spi_assert_cs(RvxSpi *spi)
{
  spi->RVX_SPI_CHIP_SELECT_REG = 0;
}

/**
 * @brief Drive the SPI controller's active-low chip select line high.
 *
 * @param[in] spi SPI controller, such as `RVX_SPI0`.
 * @pre Wait for the last transfer to finish. This call changes the line immediately.
 *
 * @code
 * while (!rvx_spi_ready(RVX_SPI0))
 *   ;
 * rvx_spi_deassert_cs(RVX_SPI0);
 * @endcode
 *
 * @see rvx_spi_assert_cs, rvx_spi_ready
 */
static inline void rvx_spi_deassert_cs(RvxSpi *spi)
{
  spi->RVX_SPI_CHIP_SELECT_REG = 1;
}

/**
 * @brief Read the SPI receive register without starting a transfer.
 *
 * The call returns immediately and leaves the register intact.
 *
 * @param[in] spi SPI controller, such as `RVX_SPI0`.
 * @return The last byte received when idle, or zero after reset before the first transfer.
 * @warning The register shifts during a transfer. Wait for rvx_spi_ready() before reading it.
 *
 * @code
 * while (!rvx_spi_ready(RVX_SPI0))
 *   ;
 * uint8_t rx_data = rvx_spi_read(RVX_SPI0);
 * @endcode
 *
 * @see rvx_spi_write, rvx_spi_transfer
 */
static inline uint8_t rvx_spi_read(RvxSpi *spi)
{
  return spi->RVX_SPI_READ_REG;
}

/**
 * @brief Start a full-duplex SPI byte transfer and return immediately.
 *
 * @param[in] spi SPI controller, such as `RVX_SPI0`.
 * @param[in] tx_data Byte to send, most significant bit first.
 * @pre Select the device and wait for rvx_spi_ready(). The controller has no transmit queue.
 * @post Wait for completion before reading the received byte or releasing chip select.
 *
 * @code
 * rvx_spi_assert_cs(RVX_SPI0);
 * while (!rvx_spi_ready(RVX_SPI0))
 *   ;
 * rvx_spi_write(RVX_SPI0, 0x9F);
 * while (!rvx_spi_ready(RVX_SPI0))
 *   ;
 * rvx_spi_deassert_cs(RVX_SPI0);
 * @endcode
 *
 * @see rvx_spi_read, rvx_spi_transfer
 */
static inline void rvx_spi_write(RvxSpi *spi, const uint8_t tx_data)
{
  spi->RVX_SPI_WRITE_REG = tx_data;
}

/**
 * @brief Send and receive one SPI byte simultaneously.
 *
 * The call waits for any previous transfer, starts a new one and polls without
 * a timeout until it finishes. Chip select remains under software control.
 *
 * @param[in] spi SPI controller, such as `RVX_SPI0`.
 * @param[in] tx_data Byte to send, most significant bit first.
 * @return The byte sampled on MISO during this transfer.
 * @pre Configure the clock and mode, then select the device.
 *
 * @code
 * // Read the first identification byte from an SPI flash device.
 * const RvxSetup setup = {.clock_frequency = 12000000U};
 * rvx_init(&setup);
 * rvx_spi_set_mode(RVX_SPI0, RVX_SPI_MODE_0);
 * rvx_spi_set_frequency(RVX_SPI0, 1000000U);
 * rvx_spi_assert_cs(RVX_SPI0);
 * rvx_spi_transfer(RVX_SPI0, 0x9F);
 * uint8_t manufacturer = rvx_spi_transfer(RVX_SPI0, 0x00);
 * rvx_spi_deassert_cs(RVX_SPI0);
 * @endcode
 *
 * @see rvx_spi_assert_cs, rvx_spi_deassert_cs, rvx_spi_write
 */
static inline uint8_t rvx_spi_transfer(RvxSpi *spi, const uint8_t tx_data)
{
  while (!rvx_spi_ready(spi))
    ;
  rvx_spi_write(spi, tx_data);
  while (!rvx_spi_ready(spi))
    ;
  return rvx_spi_read(spi);
}

#endif // __RVX_SPI_H