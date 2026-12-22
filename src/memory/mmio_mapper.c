#include <asm/paging.h>
#include <memory/error.h>
#include <memory/mmio_mapper.h>
#include <memory/page_pool.h>
#include <memory/paging.h>
#include <memory/virtual_address_arena.h>

enum memory_error mmio_mapper_map(struct mmio_mapper mapper,
                                  uintptr_t physical_address,
                                  uintptr_t *virtual_address) {
  uintptr_t address =
      virtual_address_arena_allocate(mapper.address_arena, PAGE_BYTES);
  if (!address) {
    return MEMORY_ERROR_OUT_OF_MEMORY;
  }

  struct page_attributes page_attributes = {
      .permissions = PAGE_PERMISSION_READ | PAGE_PERMISSION_WRITE,
      .memory_type = PAGE_MEMORY_DEVICE};

  const enum memory_error error =
      paging_map(physical_address, address, page_attributes, mapper.page_pool);
  if (error) {
    return error;
  }

  *virtual_address = address;
  return MEMORY_ERROR_OK;
}
