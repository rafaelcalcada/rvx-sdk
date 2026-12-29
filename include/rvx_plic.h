// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#ifndef __RVX_PLIC_H
#define __RVX_PLIC_H

#if __riscv_xlen != 32
#error "Unsupported XLEN"
#endif

#include "rvx_macros.h"

/// Number of interrupt sources managed by the PLIC.
#define RVX_PLIC_SOURCE_COUNT 16U

/// Maximum priority value that can be assigned to an interrupt source.
#define RVX_PLIC_MAX_PRIORITY 15U

/**
 * @brief Structure representing the PLIC controller register block.
 *
 * The fields of this structure follow the memory map of the RISC-V PLIC Specification v1.0.0, allowing direct access
 * to them through a pointer.
 *
 * For example:
 *
 * ```c
 * RvxPlic *rvx_plic0_base = (RvxPlic *)0x0C000000U;
 * rvx_plic_enable_source(rvx_plic0_base, 1); // Enable interrupt source 1.
 * ```
 */
typedef struct RVX_ALIGNED RvxPlic
{
  volatile uint32_t RVX_PLIC_PRIORITY_REG[1024];           ///< 0x000000: Priority registers, indexed by source ID
  volatile uint32_t RVX_PLIC_PENDING_REG;                  ///< 0x001000: Pending bits for sources 0-31
  uint32_t RVX_PLIC_RESERVED0[(0x2000U - 0x1004U) / 4U];   ///< Reserved
  volatile uint32_t RVX_PLIC_ENABLE_REG;                   ///< 0x002000: Enable bits for sources 0-31 on context 0
  uint32_t RVX_PLIC_RESERVED1[(0x200000U - 0x2004U) / 4U]; ///< Reserved
  volatile uint32_t RVX_PLIC_THRESHOLD_REG;                ///< 0x200000: Priority threshold for context 0
  volatile uint32_t RVX_PLIC_CLAIM_COMPLETE_REG;           ///< 0x200004: Claim/complete register for context 0
} RvxPlic;

/**
 * @brief Assign an arbitration priority to a PLIC source.
 *
 * Higher values win. The lowest source ID breaks a tie. Priority zero excludes
 * the source from arbitration even when enabled.
 *
 * @param[in] plic Platform-level interrupt controller, such as `RVX_PLIC0`.
 * @param[in] source_id Source ID from 1 to 16. RVX connects UART0 to source 1.
 * @param[in] priority Priority from 0 to `RVX_PLIC_MAX_PRIORITY` (15). Invalid IDs or priorities cause no write.
 *
 * @code
 * rvx_plic_set_priority(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0, RVX_PLIC_MAX_PRIORITY);
 * @endcode
 *
 * @see rvx_plic_get_priority, rvx_plic_set_threshold
 */
static inline void rvx_plic_set_priority(RvxPlic *plic, const uint8_t source_id, const uint8_t priority)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT || priority > RVX_PLIC_MAX_PRIORITY)
    return;
  plic->RVX_PLIC_PRIORITY_REG[source_id] = priority;
}

/**
 * @brief Read a PLIC source's arbitration priority.
 *
 * @param[in] plic Platform-level interrupt controller, such as `RVX_PLIC0`.
 * @param[in] source_id Source ID from 1 to 16. RVX connects UART0 to source 1.
 * @return Priority from 0 to 15, or zero for an invalid ID.
 *
 * @code
 * uint8_t priority = rvx_plic_get_priority(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0);
 * @endcode
 *
 * @see rvx_plic_set_priority
 */
static inline uint8_t rvx_plic_get_priority(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return 0U;
  return (uint8_t)plic->RVX_PLIC_PRIORITY_REG[source_id];
}

/**
 * @brief Enable a source for PLIC arbitration.
 *
 * A pending request signals the core only when its priority exceeds the threshold.
 * The SDK updates the enable register with a read followed by a write.
 *
 * @param[in] plic Platform-level interrupt controller, such as `RVX_PLIC0`.
 * @param[in] source_id Source ID from 1 to 16. RVX connects UART0 to source 1. Invalid IDs cause no write.
 *
 * @code
 * rvx_plic_enable_source(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0);
 * @endcode
 *
 * @see rvx_plic_disable_source, rvx_plic_set_priority, rvx_plic_is_source_enabled
 */
static inline void rvx_plic_enable_source(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return;
  RVX_SET_BIT(plic->RVX_PLIC_ENABLE_REG, source_id);
}

/**
 * @brief Exclude a source from PLIC arbitration.
 *
 * Complete any outstanding claim first. Disabling a source leaves its pending bit intact.
 * The SDK updates the enable register with a read followed by a write.
 *
 * @param[in] plic Platform-level interrupt controller, such as `RVX_PLIC0`.
 * @param[in] source_id Source ID from 1 to 16. RVX connects UART0 to source 1. Invalid IDs cause no write.
 *
 * @code
 * rvx_plic_disable_source(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0);
 * @endcode
 *
 * @see rvx_plic_enable_source, rvx_plic_set_priority, rvx_plic_is_source_enabled
 */
static inline void rvx_plic_disable_source(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return;
  RVX_CLR_BIT(plic->RVX_PLIC_ENABLE_REG, source_id);
}

/**
 * @brief Check the PLIC enable bit for one source.
 *
 * @param[in] plic Platform-level interrupt controller, such as `RVX_PLIC0`.
 * @param[in] source_id Source ID from 1 to 16. RVX connects UART0 to source 1.
 * @return `true` if enabled, or `false` if disabled or the ID is invalid. The check ignores priority and threshold.
 *
 * @code
 * bool enabled = rvx_plic_is_source_enabled(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0);
 * @endcode
 *
 * @see rvx_plic_enable_source, rvx_plic_disable_source
 */
static inline bool rvx_plic_is_source_enabled(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return false;
  return RVX_READ_BIT(plic->RVX_PLIC_ENABLE_REG, source_id);
}

/**
 * @brief Set the PLIC priority threshold for external interrupt notifications.
 *
 * Only enabled pending sources with priority strictly above the threshold can
 * signal the core. The threshold has no effect on claims.
 *
 * @param[in] plic Platform-level interrupt controller, such as `RVX_PLIC0`.
 * @param[in] threshold Value from 0 to 15. Larger values leave the threshold unchanged.
 *
 * @code
 * // Allow notifications for all nonzero priorities.
 * rvx_plic_set_threshold(RVX_PLIC0, 0U);
 * @endcode
 *
 * @see rvx_plic_get_threshold, rvx_plic_claim_source
 */
static inline void rvx_plic_set_threshold(RvxPlic *plic, const uint8_t threshold)
{
  if (threshold > RVX_PLIC_MAX_PRIORITY)
    return;
  plic->RVX_PLIC_THRESHOLD_REG = threshold;
}

/**
 * @brief Read the priority threshold for PLIC notifications.
 *
 * @param[in] plic Platform-level interrupt controller, such as `RVX_PLIC0`.
 * @return The current threshold from 0 to 15. The reset value is zero.
 *
 * @code
 * uint8_t threshold = rvx_plic_get_threshold(RVX_PLIC0);
 * @endcode
 *
 * @see rvx_plic_set_threshold
 */
static inline uint8_t rvx_plic_get_threshold(RvxPlic *plic)
{
  return (uint8_t)plic->RVX_PLIC_THRESHOLD_REG;
}

/**
 * @brief Claim the highest-priority enabled pending source and clear its pending bit.
 *
 * Claims ignore the threshold and exclude priority zero. The lowest source ID wins a tie.
 *
 * @param[in] plic Platform-level interrupt controller, such as `RVX_PLIC0`.
 * @return Source ID from 1 to 16, or zero if no source qualifies.
 * @post Service the device and complete the same nonzero ID before the PLIC can forward another request from it.
 *
 * @code
 * uint8_t id = rvx_plic_claim_source(RVX_PLIC0);
 * if (id == RVX_PLIC0_SOURCE_UART0 && rvx_uart_rx_ready(RVX_UART0))
 * {
 *   uint8_t byte = rvx_uart_read(RVX_UART0);
 *   // Process the received byte.
 * }
 * if (id != 0U)
 *   rvx_plic_complete_source(RVX_PLIC0, id);
 * @endcode
 *
 * @see rvx_plic_complete_source, rvx_plic_enable_source
 */
static inline uint8_t rvx_plic_claim_source(RvxPlic *plic)
{
  return (uint8_t)(plic->RVX_PLIC_CLAIM_COMPLETE_REG & 0x1FU);
}

/**
 * @brief Allow the PLIC to forward another request from a claimed source.
 *
 * @param[in] plic Platform-level interrupt controller, such as `RVX_PLIC0`.
 * @param[in] source_id ID returned by rvx_plic_claim_source(), from 1 to 16. Invalid or disabled IDs are ignored.
 * @pre Clear the device's interrupt condition first.
 * A source that stays asserted can immediately request service again.
 *
 * @code
 * // After claiming and servicing UART0, while the source is still enabled.
 * rvx_plic_complete_source(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0);
 * @endcode
 *
 * @see rvx_plic_claim_source, rvx_uart_read
 */
static inline void rvx_plic_complete_source(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return;
  plic->RVX_PLIC_CLAIM_COMPLETE_REG = source_id;
}

#endif // __RVX_PLIC_H
