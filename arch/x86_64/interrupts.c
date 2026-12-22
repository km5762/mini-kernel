#include "interrupts.h"
#include "debug/context.h"
#include "debug/logging.h"
#include "ioapic.h"
#include "lapic.h"
#include "msr.h"
#include "panic.h"
#include "uacpi/acpi.h"
#include <memory/paging.h>
#include <memory/virtual_address_arena.h>
#include <stdbool.h>
#include <stdint.h>

#define IDT_ENTRIES 256

#define LAPIC_REG_LVT_TIMER 0x320
#define LAPIC_REG_TIMER_DIV 0x3E0
#define LAPIC_REG_TIMER_INIT_COUNT 0x380
#define LAPIC_REG_TIMER_CUR_COUNT 0x390

#define LAPIC_LVT_TIMER_PERIODIC (1 << 17)
#define LAPIC_LVT_MASKED (1 << 16)

#define TIMER_VECTOR 0x40
#define LAPIC_TIMER_DIV_16 0x3 // divide bus clock by 16

#define MAX_LEGACY_IRQS 16

struct idt_entry {
  uint16_t isr_low;   // The lower 16 bits of the ISR's address
  uint16_t kernel_cs; // The GDT segment selector that the CPU will load into CS
                      // before calling the ISR
  uint8_t ist; // The IST in the TSS that the CPU will load into RSP; set to
               // zero for now
  uint8_t attributes; // Type and attributes; see the IDT page

  uint16_t
      isr_mid; // The higher 16 bits of the lower 32 bits of the ISR's address
  uint32_t isr_high; // The higher 32 bits of the ISR's address
  uint32_t reserved; // Set to zero
} __attribute__((packed));

enum interrupt_controller {
  INTERRUPT_CONTROLLER_IOAPIC,
};

struct ioapic_info {
  uint32_t gsi_base;
  struct ioapic ioapic;
};

struct interrupt_controller_ioapic {
  uint8_t pin;
  struct ioapic *ioapic;
};

struct interrupt_handler {
  uint8_t vector;
  interrupt_handler_fn handle;
  void *data;
  enum interrupt_controller controller;
  union {
    struct interrupt_controller_ioapic ioapic;
  };
};

struct irq_override {
  struct interrupt_config config;
  uint32_t gsi;
};

static struct {
  struct idt_entry idt[IDT_ENTRIES];
  uint32_t *lapic;
  uint8_t lapic_id;
  struct ioapic_info ioapics[MAX_IOAPICS];
  size_t ioapics_size;
  struct interrupt_handler handlers[IDT_ENTRIES];
  size_t next_handler;
  struct debug_context debug;
  struct irq_override irq_overrides[MAX_LEGACY_IRQS];
} interrupts;

void interrupt_dispatch(struct interrupt_frame *frame) {
  struct interrupt_handler *handler = &interrupts.handlers[frame->vector];

  if (!handler->handle) {
    LOG_ERROR(interrupts.debug.log, "Unhandled interrupt vector: %x",
              frame->vector);
    return;
  }

  handler->handle(handler, frame);
}

static void idt_set_gate(struct idt_entry *idt, uint8_t vector, void *isr,
                         uint8_t flags) {
  struct idt_entry *descriptor = &idt[vector];

  descriptor->isr_low = (uint64_t)isr & 0xFFFF;
  descriptor->kernel_cs = 0x8;
  descriptor->ist = 0;
  descriptor->attributes = flags;

  descriptor->isr_mid = ((uint64_t)isr >> 16) & 0xFFFF;
  descriptor->isr_high = ((uint64_t)isr >> 32) & 0xFFFFFFFF;
  descriptor->reserved = 0;
}

static void idt_init(struct idt_entry *idt) {
  extern void *isr_stub_table[];

  struct {
    uint16_t limit;
    struct idt_entry *base;
  } __attribute__((packed)) idtr = {sizeof(struct idt_entry) * IDT_ENTRIES - 1,
                                    idt};

  for (size_t vector = 0; vector < IDT_ENTRIES; vector++) {
    idt_set_gate(idtr.base, vector, isr_stub_table[vector], 0x8E);
  }

  __asm__ volatile("lidt %0" : : "m"(idtr));
}

enum interrupts_error interrupts_init(const struct acpi_madt *madt,
                                      struct mmio_mapper mapper,
                                      struct debug_context debug) {
  __asm__ volatile("cli");
  interrupts.debug = debug;
  interrupts.next_handler = 0x41;
  idt_init(interrupts.idt);

  for (size_t i = 0; i < MAX_LEGACY_IRQS; ++i) {
    interrupts.irq_overrides[i] =
        (struct irq_override){.gsi = i,
                              .config = {.polarity = INTERRUPT_ACTIVE_HIGH,
                                         .trigger = INTERRUPT_TRIGGER_EDGE}};
  }

  uint8_t *cur = (uint8_t *)madt->entries;
  uint8_t *end = (uint8_t *)madt + madt->hdr.length;
  while (cur + sizeof(struct acpi_entry_hdr) <= end) {
    struct acpi_entry_hdr *hdr = (struct acpi_entry_hdr *)cur;
    if (hdr->length < sizeof(*hdr) || cur + hdr->length > end) {
      break;
    }

    switch (hdr->type) {
    case ACPI_MADT_ENTRY_TYPE_LAPIC: {
      struct acpi_madt_lapic *e = (struct acpi_madt_lapic *)hdr;
      break;
    }
    case ACPI_MADT_ENTRY_TYPE_IOAPIC: {
      struct acpi_madt_ioapic *e = (struct acpi_madt_ioapic *)hdr;
      struct ioapic_info *ioapic_info =
          &interrupts.ioapics[interrupts.ioapics_size++];
      ioapic_info->gsi_base = e->gsi_base;
      const enum ioapic_error error =
          ioapic_init(&ioapic_info->ioapic, e->address, mapper);
      if (error) {
        return INTERRUPTS_ERROR_IOAPIC;
      }
      break;
    }
    case ACPI_MADT_ENTRY_TYPE_INTERRUPT_SOURCE_OVERRIDE: {
      struct acpi_madt_interrupt_source_override *e =
          (struct acpi_madt_interrupt_source_override *)hdr;
      if (e->source < MAX_LEGACY_IRQS) {
        uint8_t flags = e->flags & 0b11;
        enum interrupt_polarity polarity = INTERRUPT_ACTIVE_HIGH;
        if (flags == 0b11) {
          polarity = INTERRUPT_ACTIVE_LOW;
        }

        flags = (e->flags >> 2) & 0b11;
        enum interrupt_trigger trigger = INTERRUPT_TRIGGER_EDGE;
        if (flags == 0b11) {
          trigger = INTERRUPT_TRIGGER_LEVEL;
        }

        interrupts.irq_overrides[e->source] = (struct irq_override){
            .config = {.trigger = trigger, .polarity = polarity},
            .gsi = e->gsi};
      }
      break;
    }
    case ACPI_MADT_ENTRY_TYPE_LAPIC_ADDRESS_OVERRIDE: {
      struct acpi_madt_lapic_address_override *e =
          (struct acpi_madt_lapic_address_override *)hdr;
      interrupts.lapic = lapic_init(debug.panic, e->address, mapper);
      if (!interrupts.lapic) {
        return INTERRUPTS_ERROR_LAPIC;
      }
      break;
    }
    case ACPI_MADT_ENTRY_TYPE_LOCAL_X2APIC: {
      struct acpi_madt_x2apic *e = (struct acpi_madt_x2apic *)hdr;
      break;
    }
    case ACPI_MADT_ENTRY_TYPE_LAPIC_NMI:
    case ACPI_MADT_ENTRY_TYPE_NMI_SOURCE:
    case ACPI_MADT_ENTRY_TYPE_LOCAL_X2APIC_NMI:
      break;
    default:
      break;
    }

    cur += hdr->length;
  }

  if (!interrupts.lapic) {
    const uintptr_t ia32_apic_base_msr = 0x1b;
    interrupts.lapic =
        lapic_init(debug.panic, rdmsr(ia32_apic_base_msr), mapper);
    if (!interrupts.lapic) {
      return INTERRUPTS_ERROR_LAPIC;
    }
  }

  interrupts.lapic_id = lapic_id(interrupts.lapic);

  __asm__ volatile("sti");

  return INTERRUPTS_ERROR_OK;
}

static struct interrupt_handler *allocate_handler() {
  if (interrupts.next_handler >= IDT_ENTRIES) {
    return nullptr;
  }

  const uint8_t vector = interrupts.next_handler++;
  struct interrupt_handler *handler = &interrupts.handlers[vector];
  handler->vector = vector;

  return handler;
}

static struct ioapic_info *find_ioapic(uint32_t gsi) {
  for (size_t i = 0; i < interrupts.ioapics_size; ++i) {
    struct ioapic_info *info = &interrupts.ioapics[i];
    if (gsi >= info->gsi_base && gsi < info->gsi_base + info->ioapic.size &&
        info->ioapic.address && info->ioapic.size) {
      return info;
    }
  }
  return nullptr;
}

struct interrupt_handler *interrupts_register_gsi(uint32_t gsi) {
  struct ioapic_info *info = find_ioapic(gsi);
  if (!info) {
    return nullptr;
  }

  struct interrupt_handler *handler = allocate_handler();
  handler->controller = INTERRUPT_CONTROLLER_IOAPIC;

  const uint8_t pin = gsi - info->gsi_base;
  handler->ioapic =
      (struct interrupt_controller_ioapic){.pin = pin, .ioapic = &info->ioapic};
  return handler;
}

struct interrupt_handler *interrupts_register_irq(uint8_t irq) {
  if (irq >= MAX_LEGACY_IRQS) {
    return nullptr;
  }

  const struct irq_override *override = &interrupts.irq_overrides[irq];
  struct ioapic_info *info = find_ioapic(override->gsi);
  if (!info) {
    return nullptr;
  }

  struct interrupt_handler *handler = allocate_handler();
  handler->controller = INTERRUPT_CONTROLLER_IOAPIC;

  const uint8_t pin = override->gsi - info->gsi_base;
  handler->ioapic =
      (struct interrupt_controller_ioapic){.pin = pin, .ioapic = &info->ioapic};

  interrupt_handler_configure(handler, override->config);
  return handler;
}

void interrupt_handler_enable(struct interrupt_handler *handler) {
  switch (handler->controller) {
  case INTERRUPT_CONTROLLER_IOAPIC: {
    struct ioapic_entry entry = {};
    enum ioapic_error error =
        ioapic_read_entry(handler->ioapic.ioapic, handler->ioapic.pin, &entry);
    ASSERT(!error, interrupts.debug.panic);
    entry.vector = handler->vector;
    entry.delivery_mode = IOAPIC_DELIVERY_FIXED;
    entry.destination_mode = IOAPIC_DESTINATION_PHYSICAL;
    entry.masked = false;
    entry.destination = interrupts.lapic_id;
    error =
        ioapic_write_entry(handler->ioapic.ioapic, handler->ioapic.pin, &entry);
    ASSERT(!error, interrupts.debug.panic);
    break;
  }
  }
}

void interrupt_handler_disable(struct interrupt_handler *handler) {
  (void)handler;
}

void interrupt_handler_configure(struct interrupt_handler *handler,
                                 struct interrupt_config config) {
  switch (handler->controller) {
  case INTERRUPT_CONTROLLER_IOAPIC: {
    const enum ioapic_polarity polarity =
        config.polarity == INTERRUPT_ACTIVE_HIGH ? IOAPIC_POLARITY_HIGH
                                                 : IOAPIC_POLARITY_LOW;
    const enum ioapic_trigger trigger = config.trigger == INTERRUPT_TRIGGER_EDGE
                                            ? IOAPIC_TRIGGER_EDGE
                                            : IOAPIC_TRIGGER_LEVEL;
    struct ioapic_entry entry = {};
    enum ioapic_error error =
        ioapic_read_entry(handler->ioapic.ioapic, handler->ioapic.pin, &entry);
    ASSERT(!error, interrupts.debug.panic);
    entry.trigger = trigger;
    entry.polarity = polarity;
    error =
        ioapic_write_entry(handler->ioapic.ioapic, handler->ioapic.pin, &entry);
    ASSERT(!error, interrupts.debug.panic);
    break;
  }
  }
}

void interrupt_handler_set(struct interrupt_handler *handler,
                           interrupt_handler_fn handle, void *data) {
  handler->handle = handle;
  handler->data = data;
}

void *interrupt_handler_data(struct interrupt_handler *handler) {
  return handler->data;
}

void interrupt_handler_eoi(struct interrupt_handler *handler) {
  switch (handler->controller) {
  case INTERRUPT_CONTROLLER_IOAPIC:
    lapic_eoi(interrupts.lapic);
    break;
  }
}
