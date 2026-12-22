#pragma once

#include "uacpi/acpi.h"
#include <debug/context.h>
#include <memory/mmio_mapper.h>
#include <memory/page_pool.h>
#include <memory/virtual_address_arena.h>

#include <stdint.h>

enum [[nodiscard]] interrupts_error {
  INTERRUPTS_ERROR_OK,
  INTERRUPTS_ERROR_IOAPIC,
  INTERRUPTS_ERROR_LAPIC,
};

enum interrupts_error interrupts_init(const struct acpi_madt *madt,
                                      struct mmio_mapper mmio_mapper,
                                      struct debug_context debug);
struct interrupt_frame;
void interrupt_dispatch(struct interrupt_frame *context);

enum interrupt_trigger {
  INTERRUPT_TRIGGER_EDGE,
  INTERRUPT_TRIGGER_LEVEL,
};

enum interrupt_polarity {
  INTERRUPT_ACTIVE_HIGH,
  INTERRUPT_ACTIVE_LOW,
};

struct interrupt_config {
  enum interrupt_trigger trigger;
  enum interrupt_polarity polarity;
};

struct interrupt_handler;
void interrupt_handler_enable(struct interrupt_handler *handler);
void interrupt_handler_disable(struct interrupt_handler *handler);

void interrupt_handler_configure(struct interrupt_handler *handler,
                                 struct interrupt_config config);

struct interrupt_handler *interrupts_register_gsi(uint32_t gsi);
struct interrupt_handler *interrupts_register_irq(uint8_t irq);

struct interrupt_frame {
  // Registers saved by isr_common_stub
  uint64_t r15;
  uint64_t r14;
  uint64_t r13;
  uint64_t r12;
  uint64_t r11;
  uint64_t r10;
  uint64_t r9;
  uint64_t r8;
  uint64_t rbp;
  uint64_t rdi;
  uint64_t rsi;
  uint64_t rdx;
  uint64_t rcx;
  uint64_t rbx;
  uint64_t rax;

  // Pushed by the ISR stub
  uint64_t vector;
  uint64_t error_code;

  // Pushed by the CPU
  uint64_t rip;
  uint64_t cs;
  uint64_t rflags;

  // Only present when the CPU switches stacks
  uint64_t rsp;
  uint64_t ss;
};

typedef void (*interrupt_handler_fn)(struct interrupt_handler *handler,
                                     struct interrupt_frame *frame);

void interrupt_handler_set(struct interrupt_handler *handler,
                           interrupt_handler_fn handle, void *data);
void *interrupt_handler_data(struct interrupt_handler *handler);
void interrupt_handler_eoi(struct interrupt_handler *handler);
