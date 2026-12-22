#include "memory/mmio_mapper.h"
#include "msr.h"
#include <asm/cpuid_features.h>
#include <asm/io.h>
#include <asm/paging.h>
#include <cpuid.h>
#include <lapic.h>
#include <memory/paging.h>
#include <panic.h>

#define LAPIC_REG_ID 0x20
#define LAPIC_REG_EOI 0xB0

inline bool lapic_supported() {
  unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;

  __cpuid(1, eax, ebx, ecx, edx);

  return edx & CPUID_FEATURE_EDX_APIC;
}

void pic_disable() {
  const uint8_t mask = 0xff;
  const uint16_t master_pic_data = 0x21;
  const uint16_t slave_pic_data = 0xa1;
  outb(master_pic_data, mask);
  outb(slave_pic_data, mask);
}

static inline uint32_t lapic_read(uint32_t *lapic, uint32_t reg) {
  return *(volatile uint32_t *)((uintptr_t)lapic + reg);
}

static inline void lapic_write(uint32_t *lapic, uint32_t reg, uint32_t value) {
  *(volatile uint32_t *)((uintptr_t)lapic + reg) = value;
}

uint32_t *lapic_init(struct panic_handler panic_handler, uint64_t apic_base,
                     struct mmio_mapper mapper) {
  ASSERT(lapic_supported(), panic_handler);
  pic_disable();
  const uintptr_t ia32_apic_base_msr = 0x1b;
  const uint64_t ia32_apic_base_msr_enable = 1 << 11;
  const uint32_t lapic_reg_svr = 0xf0;
  const uint32_t lapic_svr_apic_enable = 1 << 8;
  const uint32_t lapic_spurious_vector = 0xff;

  if (!(apic_base & ia32_apic_base_msr_enable)) {
    wrmsr(ia32_apic_base_msr, apic_base | ia32_apic_base_msr_enable);
  }

  uintptr_t lapic_physical = apic_base & 0xfffff000;
  uintptr_t address = 0;
  const enum memory_error error =
      mmio_mapper_map(mapper, lapic_physical, &address);
  if (error) {
    return nullptr;
  }

  uint32_t *lapic = (uint32_t *)address;
  uint32_t svr = lapic_read(lapic, lapic_reg_svr);
  svr |= lapic_svr_apic_enable;
  svr = (svr & ~0xffu) | lapic_spurious_vector;
  lapic_write(lapic, lapic_reg_svr, svr);

  return lapic;
}

uint8_t lapic_id(uint32_t *lapic) {
  return lapic_read(lapic, LAPIC_REG_ID) >> 24;
}

void lapic_eoi(uint32_t *lapic) { lapic_write(lapic, LAPIC_REG_EOI, 0); }

#define PIT_CHANNEL0 0x40
#define PIT_COMMAND 0x43

void pit_init(uint32_t frequency) {
  const uint32_t divisor = 1193182 / frequency;

  outb(PIT_COMMAND, 0x34);
  outb(PIT_CHANNEL0, divisor & 0xff);
  outb(PIT_CHANNEL0, (divisor >> 8) & 0xff);
}
