#pragma once

#include <memory/error.h>
#include <stdint.h>

struct mmio_mapper {
  struct page_pool *page_pool;
  struct virtual_address_arena *address_arena;
};

enum memory_error mmio_mapper_map(struct mmio_mapper mapper,
                                  uintptr_t physical_address,
                                  uintptr_t *virtual_address);
