#include <drivers/input/ps2/keyboard.h>
#include <drivers/input/ps2/ps2.h>

static struct ps2_id ps2_keyboard_ids[2] = {{.id = {0xab, 0x83}, .size = 2},
                                            {.id = {0xab, 0xc1}, .size = 2}};

const struct ps2_driver ps2_drivers[1] = {
    // keyboard
    {.ids = ps2_keyboard_ids,
     .ids_size = 2,
     .driver = {.probe = ps2_keyboard_probe}}};
