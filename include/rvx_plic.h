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
 * @brief Set the priority of an interrupt source.
 *
 * Valid `priority` values range from 0 to `RVX_PLIC_MAX_PRIORITY` (inclusive). A source with priority 0 never wins
 * arbitration, effectively disabling it regardless of the state of its enable bit.
 *
 * Example usage:
 * ```c
 * // Assign the highest priority to UART0.
 * rvx_plic_set_priority(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0, RVX_PLIC_MAX_PRIORITY);
 * ```
 *
 * @param plic Base address of the PLIC controller register block.
 * @param source_id Interrupt source ID in the range 1 to `RVX_PLIC_SOURCE_COUNT`.
 * @param priority Priority value in the range 0 to `RVX_PLIC_MAX_PRIORITY`. Invalid values are ignored.
 */
static inline void rvx_plic_set_priority(RvxPlic *plic, const uint8_t source_id, const uint8_t priority)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT || priority > RVX_PLIC_MAX_PRIORITY)
    return;
  plic->RVX_PLIC_PRIORITY_REG[source_id] = priority;
}

/**
 * @brief Read the priority currently assigned to an interrupt source.
 *
 * @param plic Base address of the PLIC controller register block.
 * @param source_id Interrupt source ID in the range 1 to `RVX_PLIC_SOURCE_COUNT`.
 * @return The priority value (0-15) currently assigned to the source.
 */
static inline uint8_t rvx_plic_get_priority(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return 0U;
  return (uint8_t)plic->RVX_PLIC_PRIORITY_REG[source_id];
}

/**
 * @brief Enable interrupt requests from a specific source.
 *
 * Example usage:
 * ```c
 * // Enable UART0.
 * rvx_plic_enable_source(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0);
 * ```
 *
 * @param plic Base address of the PLIC controller register block.
 * @param source_id Interrupt source ID in the range 1 to `RVX_PLIC_SOURCE_COUNT`.
 */
static inline void rvx_plic_enable_source(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return;
  RVX_SET_BIT(plic->RVX_PLIC_ENABLE_REG, source_id);
}

/**
 * @brief Disable interrupt requests from a specific source.
 *
 * Example usage:
 * ```c
 * // Disable UART0.
 * rvx_plic_disable_source(RVX_PLIC0, RVX_PLIC0_SOURCE_UART0);
 * ```
 *
 * @param plic Base address of the PLIC controller register block.
 * @param source_id Interrupt source ID in the range 1 to `RVX_PLIC_SOURCE_COUNT`.
 */
static inline void rvx_plic_disable_source(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return;
  RVX_CLR_BIT(plic->RVX_PLIC_ENABLE_REG, source_id);
}

/**
 * @brief Return `true` if a specific interrupt source is enabled, or `false` otherwise.
 *
 * @param plic Base address of the PLIC controller register block.
 * @param source_id Interrupt source ID in the range 1 to `RVX_PLIC_SOURCE_COUNT`.
 * @return `true` if the source is enabled, `false` otherwise.
 */
static inline bool rvx_plic_is_source_enabled(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return false;
  return RVX_READ_BIT(plic->RVX_PLIC_ENABLE_REG, source_id);
}

/**
 * @brief Set the priority threshold of the PLIC.
 *
 * The PLIC only notifies the processor of pending interrupts whose priority is greater than `threshold`. A threshold
 * of 0 permits all sources with non-zero priority. The threshold does not affect claims.
 *
 * @param plic Base address of the PLIC controller register block.
 * @param threshold Threshold value in the range 0 to `RVX_PLIC_MAX_PRIORITY`. Invalid values are ignored.
 */
static inline void rvx_plic_set_threshold(RvxPlic *plic, const uint8_t threshold)
{
  if (threshold > RVX_PLIC_MAX_PRIORITY)
    return;
  plic->RVX_PLIC_THRESHOLD_REG = threshold;
}

/**
 * @brief Read the priority threshold of the PLIC.
 *
 * @param plic Base address of the PLIC controller register block.
 * @return The threshold value (0-15).
 */
static inline uint8_t rvx_plic_get_threshold(RvxPlic *plic)
{
  return (uint8_t)plic->RVX_PLIC_THRESHOLD_REG;
}

/**
 * @brief Claim the interrupt source that won PLIC arbitration.
 *
 * Claiming atomically clears the pending bit of the returned source. Once the interrupt has been serviced, call
 * `rvx_plic_complete_source()` with the same ID; the PLIC does not forward new requests from that source until then.
 *
 * Example usage:
 * ```c
 * const uint8_t source_id = rvx_plic_claim_source(RVX_PLIC0);
 * if (source_id != 0U)
 * {
 *   // Handle the interrupt raised by `source_id`.
 *   rvx_plic_complete_source(RVX_PLIC0, source_id);
 * }
 * ```
 *
 * @param plic Base address of the PLIC controller register block.
 * @return The winning source ID (1-16), or 0 if no enabled source is pending.
 */
static inline uint8_t rvx_plic_claim_source(RvxPlic *plic)
{
  return (uint8_t)(plic->RVX_PLIC_CLAIM_COMPLETE_REG & 0x1FU);
}

/**
 * @brief Signal the completion of an interrupt previously claimed with `rvx_plic_claim_source()`.
 *
 * Completions for sources that are not currently enabled are silently ignored by the PLIC.
 *
 * @param plic Base address of the PLIC controller register block.
 * @param source_id Interrupt source ID in the range 1 to `RVX_PLIC_SOURCE_COUNT`.
 */
static inline void rvx_plic_complete_source(RvxPlic *plic, const uint8_t source_id)
{
  if (source_id < 1U || source_id > RVX_PLIC_SOURCE_COUNT)
    return;
  plic->RVX_PLIC_CLAIM_COMPLETE_REG = source_id;
}

#endif // __RVX_PLIC_H
