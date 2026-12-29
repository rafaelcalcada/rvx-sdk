// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#ifndef __RVX_INTERRUPT_H
#define __RVX_INTERRUPT_H

#if __riscv_xlen != 32
#error "Unsupported XLEN"
#endif

#include "rvx_csr.h"
#include "rvx_macros.h"
#include "rvx_plic.h"

/**
 * @brief Enable machine external, timer and software interrupts.
 *
 * Set the three enable bits in `mie` and the global enable bit in `mstatus`.
 * External sources also need a PLIC enable and a priority above the threshold.
 *
 * @pre Run in machine mode and install a trap handler first. A pending interrupt can fire immediately.
 *
 * @code
 * rvx_plic_set_priority(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0, 1U);
 * rvx_plic_enable_source(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0);
 * rvx_interrupt_enable_m();
 * @endcode
 *
 * @see rvx_interrupt_disable_m, rvx_init
 */
static inline void rvx_interrupt_enable_m()
{
  RVX_CSR_SET(RVX_CSR_MIE_ADDR, 0x888);
  RVX_CSR_SET(RVX_CSR_MSTATUSL_ADDR, RVX_CSR_MSTATUSL_MIE_BITMASK);
}

/**
 * @brief Disable machine external, timer and software interrupts.
 *
 * Clear the three enable bits in `mie` and the global enable bit in `mstatus`.
 * Pending requests and PLIC configuration remain intact.
 *
 * @pre Run in machine mode.
 * @note The SDK does not save the previous interrupt mask. Enabling interrupts again enables all three classes.
 *
 * @code
 * rvx_interrupt_disable_m();
 * @endcode
 *
 * @see rvx_interrupt_enable_m
 */
static inline void rvx_interrupt_disable_m()
{
  RVX_CSR_CLEAR(RVX_CSR_MIE_ADDR, 0x888);
  RVX_CSR_CLEAR(RVX_CSR_MSTATUSL_ADDR, RVX_CSR_MSTATUSL_MIE_BITMASK);
}

#endif // __RVX_INTERRUPT_H