#include "kernel.h"
#include "algorithms/alignment.h"
#include "asm/paging.h"
#include "debug/logging.h"
#include "graphics/font_bitmaps.h"
#include "graphics/graphics.h"
#include "graphics/terminal.h"
#include "interrupts.h"
#include "memory/memory_pool.h"
#include "memory/mmio_mapper.h"
#include "memory/paging.h"
#include "memory/virtual_address_arena.h"
#include "panic.h"
#include "uacpi/acpi.h"
#include "uacpi/status.h"
#include "uacpi/tables.h"
#include "uacpi/uacpi.h"
#include <memory/paging.h>

#include <stddef.h>
#include <stdint.h>

static struct kernel kernel;

extern unsigned char kernel_physical_end[];

void handle_timer(struct interrupt_handler *handler, struct interrupt_frame *) {
  struct log_handler *log = interrupt_handler_data(handler);
  LOG_INFO(*log, "TIMER");
  interrupt_handler_eoi(handler);
}

void kernel_main(unsigned long magic, unsigned long multiboot_address) {
  (void)magic;
  struct boot_info boot_info = {0};
  boot_info_extract(kernel_physical_to_virtual_address(multiboot_address),
                    &boot_info);
  kernel.direct_map_physical_end =
      paging_init_direct_map(boot_info.memory.max_physical_address);
  const uintptr_t virtual_addresses_start = align_up(
      physical_to_virtual_address(boot_info.memory.max_physical_address),
      PAGE_LARGE_BYTES);
  const size_t virtual_addresses_size =
      KERNEL_VIRTUAL_BASE - virtual_addresses_start;
  kernel.virtual_address_arena = virtual_address_arena_create(
      virtual_addresses_start, virtual_addresses_size);
  kernel.page_pool = page_pool_create(
      &boot_info.memory, (uintptr_t)kernel_physical_end, kernel.debug.panic);
  kernel.memory_pool =
      memory_pool_create(&kernel.page_pool, kernel.debug.panic);
  kernel.graphics = graphics_create(&boot_info.framebuffer);
  kernel.terminal = terminal_create(&kernel.graphics, &uni2_terminus16);
  kernel.debug.panic = panic_create_handler_terminal(&kernel.terminal);
  kernel.debug.log = log_create_handler_terminal(&kernel.terminal);
  uacpi_set_kernel(&kernel);
  uacpi_set_rsdp(
      kernel_virtual_to_physical_address((uintptr_t)boot_info.hardware.xsdp));
  static uint8_t early_buf[4096]; // temporary table bookkeeping

  uacpi_status st =
      uacpi_setup_early_table_access(early_buf, sizeof(early_buf));
  if (uacpi_unlikely_error(st)) { /* uacpi_status_to_string(st) */
    LOG_ERROR(kernel.debug.log, "%s", uacpi_status_to_string(st));
    return;
  }

  uacpi_table tbl = {0};
  st = uacpi_table_find_by_signature("APIC", &tbl);
  if (uacpi_unlikely_error(st)) {
    LOG_ERROR(kernel.debug.log, "%s", uacpi_status_to_string(st));
    return;
  }

  struct acpi_madt *madt = (struct acpi_madt *)tbl.ptr;
  const enum interrupts_error error = interrupts_init(
      madt,
      (struct mmio_mapper){.address_arena = &kernel.virtual_address_arena,
                           .page_pool = &kernel.page_pool},
      kernel.debug);
  LOG_INFO(kernel.debug.log, "interrupts init with %d", error);

  struct interrupt_handler *handler = interrupts_register_irq(0);
  LOG_INFO(kernel.debug.log, "handler: %p", handler);
  interrupt_handler_set(handler, handle_timer, &kernel.debug.log);
  interrupt_handler_enable(handler);
  LOG_INFO(kernel.debug.log, "enabled handler");

  uacpi_table_unref(&tbl);

  while (true)
    ;
  // idt_init();
  // lapic = apic_enable(kernel.debug.panic);
  // interrupts_enable();
  // interrupts_set_descriptor(0, zero_handler,
  //                           INTERRUPT_DESCRIPTOR_FLAGS_TRAP_GATE);
  // volatile int a = 1;
  // volatile int b = 0;
  // volatile int c = a / b;
  //
  // (void)c;
}
