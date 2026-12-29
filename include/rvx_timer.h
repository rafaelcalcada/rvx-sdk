// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#ifndef __RVX_TIMER_H
#define __RVX_TIMER_H

#if __riscv_xlen != 32
#error "Unsupported XLEN"
#endif

#include "rvx_macros.h"

/**
 * @brief Structure representing the Timer controller register block.
 *
 * The fields are laid out in the same order as the hardware registers, allowing direct access through a pointer.
 *
 * For example:
 *
 * ```c
 * RvxTimer *rvx_timer0_base = (RvxTimer *)0x40001000U;
 * rvx_timer_start_counter(rvx_timer0_base);
 * ```
 */
typedef struct RVX_ALIGNED RvxTimer
{
  volatile uint32_t RVX_TIMER_COUNTER_ENABLE_REG; ///< RVX Timer Counter Enable Register.
  volatile uint32_t RVX_TIMER_COUNTERL_REG;       ///< Lower 32 bits of the RVX Timer Counter Register.
  volatile uint32_t RVX_TIMER_COUNTERH_REG;       ///< Upper 32 bits of the RVX Timer Counter Register.
  volatile uint32_t RVX_TIMER_COMPAREL_REG;       ///< Lower 32 bits of the RVX Timer Compare Register.
  volatile uint32_t RVX_TIMER_COMPAREH_REG;       ///< Upper 32 bits of the RVX Timer Compare Register.
} RvxTimer;

/**
 * @brief Start or resume counting system clock cycles.
 *
 * The counter advances once per cycle from its current value. Counting is enabled after reset.
 *
 * @param[in] timer Timer controller, such as `RVX_TIMER0`.
 *
 * @code
 * rvx_timer_start_counter(RVX_TIMER0);
 * @endcode
 *
 * @see rvx_timer_stop_counter
 */
static inline void rvx_timer_start_counter(RvxTimer *timer)
{
  timer->RVX_TIMER_COUNTER_ENABLE_REG = 1U;
}

/**
 * @brief Pause the timer without clearing the count.
 *
 * The comparison remains active. Stopping the timer alone cannot clear an asserted timer interrupt.
 *
 * @param[in] timer Timer controller, such as `RVX_TIMER0`.
 *
 * @code
 * rvx_timer_stop_counter(RVX_TIMER0);
 * @endcode
 *
 * @see rvx_timer_start_counter
 */
static inline void rvx_timer_stop_counter(RvxTimer *timer)
{
  timer->RVX_TIMER_COUNTER_ENABLE_REG = 0U;
}

/**
 * @brief Check whether the timer counter is enabled.
 *
 * @param[in] timer Timer controller, such as `RVX_TIMER0`.
 * @return `true` while counting is enabled, otherwise `false`.
 *
 * @code
 * bool running = rvx_timer_is_counting(RVX_TIMER0);
 * @endcode
 *
 * @see rvx_timer_start_counter
 */
static inline bool rvx_timer_is_counting(RvxTimer *timer)
{
  return timer->RVX_TIMER_COUNTER_ENABLE_REG != 0U;
}

/**
 * @brief Set the timer count in system clock cycles.
 *
 * The SDK updates the counter in separate writes. Stop counting first if the value must remain fixed.
 *
 * @param[in] timer Timer controller, such as `RVX_TIMER0`.
 * @param[in] counter_value New count. A count at or above the compare value requests a timer interrupt.
 *
 * @code
 * rvx_timer_stop_counter(RVX_TIMER0);
 * rvx_timer_set_counter(RVX_TIMER0, 1000000U);
 * @endcode
 *
 * @see rvx_timer_get_counter
 */
static inline void rvx_timer_set_counter(RvxTimer *timer, uint64_t counter_value)
{
  timer->RVX_TIMER_COUNTERL_REG = 0x00000000U; // Temporarily set lower 32 bits to 0.
  timer->RVX_TIMER_COUNTERH_REG = (uint32_t)(counter_value >> 32);
  timer->RVX_TIMER_COUNTERL_REG = (uint32_t)counter_value;
}

/**
 * @brief Reset the timer count to zero.
 *
 * The enable and compare registers stay unchanged. A running timer continues counting after the reset.
 *
 * @param[in] timer Timer controller, such as `RVX_TIMER0`.
 * @note Resetting the count clears the interrupt condition only if the compare value is greater than zero.
 *
 * @code
 * rvx_timer_reset_counter(RVX_TIMER0);
 * @endcode
 *
 * @see rvx_timer_set_counter
 */
static inline void rvx_timer_reset_counter(RvxTimer *timer)
{
  rvx_timer_set_counter(timer, 0U);
}

/**
 * @brief Read the timer count without stopping the counter.
 *
 * The SDK retries if the upper word changes while reading the lower word.
 *
 * @param[in] timer Timer controller, such as `RVX_TIMER0`.
 * @return Current 64-bit count in system clock cycles.
 *
 * @code
 * uint64_t ticks = rvx_timer_get_counter(RVX_TIMER0);
 * @endcode
 *
 * @see rvx_timer_set_counter
 */
static inline uint64_t rvx_timer_get_counter(RvxTimer *timer)
{
  uint32_t hi1, hi2, lo;
  do
  {
    hi1 = timer->RVX_TIMER_COUNTERH_REG;
    lo = timer->RVX_TIMER_COUNTERL_REG;
    hi2 = timer->RVX_TIMER_COUNTERH_REG;
  } while (hi1 != hi2);
  return ((uint64_t)hi2 << 32) | lo;
}

/**
 * @brief Set the timer interrupt threshold.
 *
 * The timer requests an interrupt while the count is greater than or equal to this value.
 * The request goes directly to the core, bypassing the PLIC.
 *
 * @param[in] timer Timer controller, such as `RVX_TIMER0`.
 * @param[in] compare_value Absolute counter threshold in clock cycles. Zero keeps the interrupt asserted.
 * @note Install a handler before enabling interrupts.
 * Move the threshold ahead of the count or reset the count to rearm.
 *
 * @code
 * // Request an interrupt after one second at 12 MHz.
 * rvx_timer_stop_counter(RVX_TIMER0);
 * rvx_timer_reset_counter(RVX_TIMER0);
 * rvx_timer_set_compare(RVX_TIMER0, 12000000U);
 * rvx_timer_start_counter(RVX_TIMER0);
 * @endcode
 *
 * @see rvx_timer_get_compare, rvx_interrupt_enable_m
 */
static inline void rvx_timer_set_compare(RvxTimer *timer, uint64_t compare_value)
{
  timer->RVX_TIMER_COMPAREL_REG = 0xFFFFFFFFU;
  timer->RVX_TIMER_COMPAREH_REG = (uint32_t)(compare_value >> 32);
  timer->RVX_TIMER_COMPAREL_REG = (uint32_t)compare_value;
}

/**
 * @brief Read the timer interrupt threshold.
 *
 * The SDK reads two words. Avoid concurrent changes to the compare value during this call.
 *
 * @param[in] timer Timer controller, such as `RVX_TIMER0`.
 * @return Absolute threshold in clock cycles. The reset value is `UINT64_MAX`.
 *
 * @code
 * uint64_t threshold = rvx_timer_get_compare(RVX_TIMER0);
 * @endcode
 *
 * @see rvx_timer_set_compare
 */
static inline uint64_t rvx_timer_get_compare(RvxTimer *timer)
{
  return ((uint64_t)timer->RVX_TIMER_COMPAREH_REG << 32) | timer->RVX_TIMER_COMPAREL_REG;
}

#endif // __RVX_TIMER_H