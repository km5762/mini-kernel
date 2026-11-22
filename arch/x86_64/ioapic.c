#include "ioapic.h"

static void ioapic_write(const uintptr_t apic_base, const uint8_t offset,
                         const uint32_t val) {
  /* tell IOREGSEL where we want to write to */
  *(volatile uint32_t *)(apic_base) = offset;
  /* write the value to IOWIN */
  *(volatile uint32_t *)(apic_base + 0x10) = val;
}

static uint32_t ioapic_read(const uintptr_t apic_base, const uint8_t offset) {
  /* tell IOREGSEL where we want to read from */
  *(volatile uint32_t *)(apic_base) = offset;
  /* return the data from IOWIN */
  return *(volatile uint32_t *)(apic_base + 0x10);
}

static uint32_t entry_low(const struct ioapic_entry *e) {
  return (uint32_t)e->vector | ((uint32_t)e->delivery_mode << 8) |
         ((uint32_t)e->destination_mode << 11) | ((uint32_t)e->polarity << 13) |
         ((uint32_t)e->trigger << 15) | ((uint32_t)e->masked << 16);
}

static uint32_t entry_high(const struct ioapic_entry *e) {
  return (uint32_t)e->destination << 24;
}

void ioapic_write_entry(uintptr_t base, uint8_t pin,
                        const struct ioapic_entry *e) {
  const uint8_t start = 0x10;
  const uint8_t reg = start + 2 * pin;

  ioapic_write(base, reg + 1, entry_high(e));
  ioapic_write(base, reg, entry_low(e));
}
