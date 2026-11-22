#pragma once
#include <panic.h>
#include <stdint.h>

bool apic_supported();

void pic_disable();

uint32_t *apic_init(struct panic_handler panic_handler, uint64_t apic_base);
