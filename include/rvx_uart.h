// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#ifndef __RVX_UART_H
#define __RVX_UART_H

#if __riscv_xlen != 32
#error "Unsupported XLEN"
#endif

#include "rvx_csr.h"
#include "rvx_macros.h"

#define RVX_UART_STATUS_TX_READY_MASK 0x1U ///< UART transmit-ready status bit.
#define RVX_UART_STATUS_RX_READY_MASK 0x2U ///< UART receive-ready status bit.

/**
 * @brief Structure representing the UART controller register block.
 *
 * The fields of this structure are laid out in the same order as the hardware registers,
 * allowing direct access to them through a pointer.
 *
 * For example:
 *
 * ```c
 * RvxUart *rvx_uart0_base = (RvxUart *)0x40000000U;
 * uint32_t uart_status = rvx_uart0_base->RVX_UART_STATUS_REG; // Read the status register of UART0.
 * ```
 */
typedef struct RVX_ALIGNED RvxUart
{
  volatile uint32_t RVX_UART_WRITE_REG;  ///< RVX UART Write Register.
  volatile uint32_t RVX_UART_READ_REG;   ///< RVX UART Read Register.
  volatile uint32_t RVX_UART_STATUS_REG; ///< RVX UART Status Register.
  volatile uint32_t RVX_UART_BAUD_REG;   ///< RVX UART Baud Rate Configuration Register.
} RvxUart;

/**
 * @brief Set the number of system clock cycles per UART bit.
 *
 * The baud rate equals the system clock frequency in Hz divided by `clock_divider`.
 *
 * @param[in] uart UART controller, such as `RVX_UART0`.
 * @param[in] clock_divider Cycles per bit, from 1 to `UINT32_MAX`. Zero leaves the divider unchanged.
 * @note The UART resets with a zero divider and cannot send or receive until configured.
 *
 * @code
 * // 12 MHz / 1250 = 9600 baud.
 * rvx_uart_set_clock_divider(RVX_UART0, 1250U);
 * @endcode
 *
 * @see rvx_uart_set_baud_rate
 */
static inline void rvx_uart_set_clock_divider(RvxUart *uart, uint32_t clock_divider)
{
  if (clock_divider == 0U)
    return;
  uart->RVX_UART_BAUD_REG = clock_divider;
}

/**
 * @brief Configure the UART for the closest available baud rate.
 *
 * The SDK selects an integer divider. Divide the system clock frequency in Hz
 * by the returned divider to calculate the actual baud rate.
 *
 * @param[in] uart UART controller, such as `RVX_UART0`.
 * @param[in] requested_baud_rate Desired baud rate, from 1 up to the system clock frequency in Hz.
 * @return The selected divider, or zero if the clock frequency is unset or the request is out of range.
 * An invalid request leaves the previous divider unchanged.
 * @pre Run in machine mode and record the system clock frequency with rvx_init() first.
 *
 * @code
 * const RvxSetup setup = {.clock_frequency = 12000000U};
 * rvx_init(&setup);
 * uint32_t divider = rvx_uart_set_baud_rate(RVX_UART0, 9600U);
 * @endcode
 *
 * @see rvx_uart_set_clock_divider, rvx_uart_print
 */
static inline uint32_t rvx_uart_set_baud_rate(RvxUart *uart, uint32_t requested_baud_rate)
{
  uint32_t clock_frequency;
  RVX_CSR_READ(RVX_CSR_CLOCK_FREQUENCY_ADDR, clock_frequency);

  if (requested_baud_rate == 0U || requested_baud_rate > clock_frequency || clock_frequency == 0U)
    return 0U;

  const uint32_t lower_divider = clock_frequency / requested_baud_rate;
  const uint32_t remainder = clock_frequency % requested_baud_rate;
  if (remainder == 0U)
  {
    uart->RVX_UART_BAUD_REG = lower_divider;
    return lower_divider;
  }

  const uint32_t upper_divider = lower_divider + 1U;
  const uint64_t lower_error_scaled = (uint64_t)remainder * upper_divider;
  const uint64_t upper_error_scaled = (uint64_t)(requested_baud_rate - remainder) * lower_divider;
  uart->RVX_UART_BAUD_REG = lower_error_scaled <= upper_error_scaled ? lower_divider : upper_divider;
  return uart->RVX_UART_BAUD_REG;
}

/**
 * @brief Check whether the UART can accept another byte without waiting.
 *
 * @param[in] uart UART controller, such as `RVX_UART0`.
 * @return `true` when the transmitter is idle and the baud divider is nonzero, otherwise `false`.
 *
 * @code
 * if (rvx_uart_tx_ready(RVX_UART0))
 *   rvx_uart_write(RVX_UART0, 0x55U);
 * @endcode
 *
 * @see rvx_uart_write, rvx_uart_set_baud_rate
 */
static inline bool rvx_uart_tx_ready(RvxUart *uart)
{
  return (uart->RVX_UART_STATUS_REG & RVX_UART_STATUS_TX_READY_MASK) != 0U;
}

/**
 * @brief Check for an unread UART byte without clearing the receive interrupt.
 *
 * @param[in] uart UART controller, such as `RVX_UART0`.
 * @return `true` when a byte is waiting for a read, otherwise `false`.
 * @note The receiver waits for software to read the byte before accepting another.
 *
 * @code
 * if (rvx_uart_rx_ready(RVX_UART0))
 * {
 *   uint8_t byte = rvx_uart_read(RVX_UART0);
 *   // Process the byte here.
 * }
 * @endcode
 *
 * @see rvx_uart_read
 */
static inline bool rvx_uart_rx_ready(RvxUart *uart)
{
  return (uart->RVX_UART_STATUS_REG & RVX_UART_STATUS_RX_READY_MASK) != 0U;
}

/**
 * @brief Read the last received byte and clear the UART receive interrupt.
 *
 * The read returns immediately and clears the receive-ready flag. The byte
 * remains in the data register until another byte arrives.
 *
 * @param[in] uart UART controller, such as `RVX_UART0`.
 * @return The last byte received, or zero before the first byte arrives.
 * @note Check rvx_uart_rx_ready() to distinguish a new zero byte from an empty receiver.
 *
 * @code
 * while (!rvx_uart_rx_ready(RVX_UART0))
 *   ;
 * uint8_t rx_data = rvx_uart_read(RVX_UART0);
 * @endcode
 *
 * @see rvx_uart_rx_ready, rvx_plic_complete_source
 */
static inline uint8_t rvx_uart_read(RvxUart *uart)
{
  return uart->RVX_UART_READ_REG;
}

/**
 * @brief Start transmitting one UART byte and return immediately.
 *
 * @param[in] uart UART controller, such as `RVX_UART0`.
 * @param[in] tx_data Byte to transmit.
 * @warning The UART ignores writes while busy or while its baud divider is zero.
 *
 * @code
 * while (!rvx_uart_tx_ready(RVX_UART0))
 *   ;
 * rvx_uart_write(RVX_UART0, 0x55U);
 * @endcode
 *
 * @see rvx_uart_tx_ready, rvx_uart_print
 */
static inline void rvx_uart_write(RvxUart *uart, uint8_t tx_data)
{
  uart->RVX_UART_WRITE_REG = tx_data;
}

/**
 * @brief Send a null-terminated string over the UART.
 *
 * The UART sends each byte up to the first null character, without appending
 * a newline. The call waits for the transmitter before each byte and after the last byte.
 *
 * @param[in] uart UART controller, such as `RVX_UART0`.
 * @param[in] str Null-terminated string to transmit.
 * @warning Polling has no timeout. Set a nonzero baud divider first or the call waits indefinitely.
 *
 * @code
 * const RvxSetup setup = {.clock_frequency = 12000000U};
 * rvx_init(&setup);
 * rvx_uart_set_baud_rate(RVX_UART0, 9600U);
 * rvx_uart_print(RVX_UART0, "Hello World, RVX!\n");
 * @endcode
 *
 * @see rvx_uart_set_baud_rate, rvx_uart_write
 */
static inline void rvx_uart_print(RvxUart *uart, const char *str)
{
  while (*str)
  {
    while (!rvx_uart_tx_ready(uart))
      ;
    rvx_uart_write(uart, *str++);
  }
  while (!rvx_uart_tx_ready(uart))
    ;
}

#endif // __RVX_UART_H