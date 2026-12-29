// SPDX-License-Identifier: MIT
// Copyright (c) 2020-2026 RVX Project Contributors

#include "rvx_uart.h"

__attribute__((weak)) void rvx_exception_handler(uint32_t exception_cause)
{
  (void)exception_cause;
  rvx_uart_print((RvxUart *)0x40000000U, "ERROR: rvx_exception_handler not implemented.\n");
  while (1)
    ;
}

__attribute__((weak)) void rvx_interrupt_handler(uint32_t interrupt_cause)
{
  (void)interrupt_cause;
  rvx_uart_print((RvxUart *)0x40000000U, "ERROR: rvx_interrupt_handler not implemented.\n");
  while (1)
    ;
}

/**
 * @brief Dispatch a machine trap to the application's interrupt or exception handler.
 *
 * The default trap entry reads `mcause` and passes its full value to
 * `rvx_interrupt_handler` for interrupts or `rvx_exception_handler` for exceptions.
 * Override the weak handlers to service the cause before returning. Each default
 * handler attempts to print an error on UART0 and then loops forever.
 * If the baud divider is zero, the print call itself waits indefinitely.
 *
 * @warning Install this entry through `RVX_DEFAULT_TRAP_HANDLER`. Only the processor
 * should enter it on a trap. A normal C call cannot supply the required trap state.
 *
 * @code
 * const RvxSetup setup = {.trap_handler = RVX_DEFAULT_TRAP_HANDLER};
 * rvx_init(&setup);
 * @endcode
 *
 * @see rvx_init, rvx_interrupt_enable_m
 */
__attribute__((weak, interrupt("machine"), aligned(4))) void rvx_trap_handler(void)
{
  uint32_t mcause;
  asm volatile("csrr %0, mcause" : "=r"(mcause));
  if (mcause & 0x80000000)
    rvx_interrupt_handler(mcause);
  else
    rvx_exception_handler(mcause);
}
