#pragma once
#include <memory/mmio_mapper.h>
#include <panic.h>
#include <stdint.h>

bool lapic_supported();

void pic_disable();

uint32_t *lapic_init(struct panic_handler panic_handler, uint64_t apic_base,
                     struct mmio_mapper mapper);

uint8_t lapic_id(uint32_t *lapic);

void lapic_eoi(uint32_t *lapic);

void pit_init(uint32_t frequency);
