// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#ifndef RVX_SETUP_H
#define RVX_SETUP_H

#if __riscv_xlen != 32
#error "Unsupported XLEN"
#endif

#include "rvx_csr.h"
#include "rvx_macros.h"

extern void rvx_trap_handler(void);

#define RVX_DEFAULT_TRAP_HANDLER &rvx_trap_handler

/// @brief Structure representing the setup configuration for RVX.
typedef struct RVX_ALIGNED RvxSetup
{
  uint32_t clock_frequency;   ///< Frequency (in Hz) of the clock signal driving RVX
  void (*trap_handler)(void); ///< Address of the trap handler function
} RvxSetup;

/**
 * @brief Record the system clock frequency and install a machine trap handler.
 *
 * A nonzero `clock_frequency` sets the clock frequency CSR in Hz. This value
 * guides baud rate and bus frequency calculations. The hardware clock stays unchanged.
 * A non-null `trap_handler` sets `mtvec` to the handler address in direct mode.
 *
 * @param[in] rvx_setup Settings to apply, or `NULL` to leave both CSRs unchanged.
 * @pre Run in machine mode. Align the trap handler to four bytes because the SDK clears the low two address bits.
 * @note A zero frequency or null handler leaves the corresponding CSR unchanged.
 *
 * @code
 * const RvxSetup setup = {
 *     .clock_frequency = 12000000U,
 *     .trap_handler = RVX_DEFAULT_TRAP_HANDLER
 * };
 * rvx_init(&setup);
 * @endcode
 *
 * @see rvx_get_clock_frequency, rvx_trap_handler
 */
static inline void rvx_init(const RvxSetup *rvx_setup)
{
  if (!rvx_setup)
    return;

  if (rvx_setup->clock_frequency)
    RVX_CSR_WRITE(RVX_CSR_CLOCK_FREQUENCY_ADDR, rvx_setup->clock_frequency);

  if (rvx_setup->trap_handler)
    RVX_CSR_WRITE(RVX_CSR_MTVEC_ADDR, (uint32_t)rvx_setup->trap_handler & ~0x3);
}

/**
 * @brief Read the system clock frequency stored in the RVX clock frequency CSR.
 *
 * @pre Run in machine mode.
 * @return The configured frequency in Hz, or zero after reset until software sets it.
 *
 * @code
 * uint32_t ticks_per_second = rvx_get_clock_frequency();
 * @endcode
 *
 * @see rvx_init
 */
static inline uint32_t rvx_get_clock_frequency(void)
{
  uint32_t clock_frequency;
  RVX_CSR_READ(RVX_CSR_CLOCK_FREQUENCY_ADDR, clock_frequency);
  return clock_frequency;
}

#endif // RVX_SETUP_H