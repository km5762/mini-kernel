#include "ioapic.h"
#include "memory/paging.h"

#define IOAPIC_REG_ID 0x00
#define IOAPIC_REG_VER 0x01
#define IOAPIC_REG_REDTBL 0x10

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

static inline uint8_t pin_to_register(uint8_t pin) {
  return IOAPIC_REG_REDTBL + 2 * pin;
}

enum ioapic_error ioapic_init(struct ioapic *ioapic, uintptr_t physical_address,
                              struct mmio_mapper mapper) {
  uintptr_t address = 0;
  const enum memory_error error =
      mmio_mapper_map(mapper, physical_address, &address);
  if (error) {
    return IOAPIC_ERROR_MAPPING;
  }
  ioapic->address = address;
  const uint32_t version = ioapic_read(ioapic->address, IOAPIC_REG_VER);
  ioapic->size = ((version >> 16) & 0xff) + 1;
  return IOAPIC_ERROR_OK;
}

enum ioapic_error ioapic_write_entry(struct ioapic *ioapic, uint8_t pin,
                                     const struct ioapic_entry *e) {
  if (pin >= ioapic->size) {
    return IOAPIC_ERROR_PIN_OUT_OF_RANGE;
  }

  const uint8_t reg = pin_to_register(pin);

  ioapic_write(ioapic->address, reg + 1, entry_high(e));
  ioapic_write(ioapic->address, reg, entry_low(e));

  return IOAPIC_ERROR_OK;
}

enum ioapic_error ioapic_read_entry(struct ioapic *ioapic, uint8_t pin,
                                    struct ioapic_entry *e) {
  if (pin >= ioapic->size) {
    return IOAPIC_ERROR_PIN_OUT_OF_RANGE;
  }

  const uint8_t reg = pin_to_register(pin);

  const uint32_t low = ioapic_read(ioapic->address, reg);
  const uint32_t high = ioapic_read(ioapic->address, reg + 1);

  *e = (struct ioapic_entry){
      .vector = low & 0xff,
      .delivery_mode = (low >> 8) & 0x7,
      .destination_mode = (low >> 11) & 0x1,
      .polarity = (low >> 13) & 0x1,
      .trigger = (low >> 15) & 0x1,
      .masked = (low >> 16) & 0x1,
      .destination = high >> 24,
  };

  return IOAPIC_ERROR_OK;
}
