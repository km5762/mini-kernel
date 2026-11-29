#pragma once

#define PAGE_BSS_SIZE (8 * 1024 * 1024)

#define PAGE_ENTRY_ADDRESS(entry) (entry & 0x000ffffffffff000)
#define PAGE_ENTRY_PRESENT 1
#define PAGE_ENTRY_WRITABLE (1 << 1)
#define PAGE_ENTRY_USER (1 << 2)
#define PAGE_ENTRY_WRITE_THROUGH (1 << 3)
#define PAGE_ENTRY_CACHE_DISABLE (1 << 4)
#define PAGE_ENTRY_LARGE (1 << 7)
#define PML4_INDEX(va) (((va) >> 39) & 0x1ff)
#define PDPT_INDEX(va) (((va) >> 30) & 0x1ff)
#define PD_INDEX(va) (((va) >> 21) & 0x1ff)
#define PT_INDEX(va) (((va) >> 12) & 0x1ff)
