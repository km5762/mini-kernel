#pragma once
#include "page_pool.h"
#include <memory/error.h>
#include <stdint.h>

// These must be used before paging_init
uintptr_t kernel_physical_to_virtual_address(uintptr_t physical_address);
uintptr_t kernel_virtual_to_physical_address(uintptr_t virtual_address);

// These are only safe to use after paging_init
uintptr_t physical_to_virtual_address(uintptr_t physical_address);
uintptr_t virtual_to_physical_address(uintptr_t virtual_address);

uintptr_t paging_init_direct_map(uintptr_t max_physical_address);

enum page_permissions {
  PAGE_PERMISSION_READ = 1 << 0,
  PAGE_PERMISSION_WRITE = 1 << 1,
  PAGE_PERMISSION_EXEC = 1 << 2,
  PAGE_PERMISSION_USER = 1 << 3,
};

enum page_memory_type {
  PAGE_MEMORY_NORMAL,
  PAGE_MEMORY_DEVICE,
};

enum page_mapping_flags {
  PAGE_MAPPING_GLOBAL = 1 << 0,
};

struct page_attributes {
  enum page_permissions permissions;
  enum page_memory_type memory_type;
  enum page_mapping_flags mapping_flags;
};

enum memory_error paging_map(uintptr_t physical_address,
                             uintptr_t virtual_address,
                             struct page_attributes attributes,
                             struct page_pool *page_pool);
enum memory_error paging_map_range(uintptr_t physical_address,
                                   uintptr_t virtual_address, size_t pages,
                                   struct page_attributes attributes,
                                   struct page_pool *page_pool);
void flush_tlb();
