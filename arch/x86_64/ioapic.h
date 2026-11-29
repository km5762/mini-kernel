#include <memory/mmio_mapper.h>
#include <stdint.h>

#define MAX_IOAPICS 256

struct ioapic {
  uintptr_t address;
  uint8_t size;
};

enum ioapic_delivery_mode {
  IOAPIC_DELIVERY_FIXED = 0,
  IOAPIC_DELIVERY_LOWEST = 1,
  IOAPIC_DELIVERY_SMI = 2,
  IOAPIC_DELIVERY_NMI = 4,
  IOAPIC_DELIVERY_INIT = 5,
  IOAPIC_DELIVERY_EXTINT = 7,
};

enum ioapic_destination_mode {
  IOAPIC_DESTINATION_PHYSICAL = 0,
  IOAPIC_DESTINATION_LOGICAL = 1
};
enum ioapic_polarity { IOAPIC_POLARITY_HIGH = 0, IOAPIC_POLARITY_LOW = 1 };
enum ioapic_trigger { IOAPIC_TRIGGER_EDGE = 0, IOAPIC_TRIGGER_LEVEL = 1 };

struct ioapic_entry {
  uint8_t vector;
  enum ioapic_delivery_mode delivery_mode;
  enum ioapic_destination_mode destination_mode;
  enum ioapic_polarity polarity;
  enum ioapic_trigger trigger;
  bool masked;
  uint8_t destination; /* APIC ID (physical) or logical dest */
};

enum [[nodiscard]] ioapic_error {
  IOAPIC_ERROR_OK,
  IOAPIC_ERROR_PIN_OUT_OF_RANGE,
  IOAPIC_ERROR_MAPPING,
};

enum ioapic_error ioapic_init(struct ioapic *ioapic, uintptr_t physical_address,
                              struct mmio_mapper mapper);
enum ioapic_error ioapic_write_entry(struct ioapic *ioapic, uint8_t pin,
                                     const struct ioapic_entry *e);
enum ioapic_error ioapic_read_entry(struct ioapic *ioapic, uint8_t pin,
                                    struct ioapic_entry *e);
