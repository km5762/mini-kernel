#pragma once

#include "panic.h"
#include "uacpi/acpi.h"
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
                                      struct panic_handler panic_handler);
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
