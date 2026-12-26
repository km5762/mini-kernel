#include <debug/context.h>
#include <debug/logging.h>
#include <drivers/input/ps2/keyboard.h>
#include <drivers/input/ps2/ps2.h>
#include <interrupts.h>

static struct ps2_id ids[2] = {{.id = {0xab, 0x83}, .size = 2},
                               {.id = {0xab, 0xc1}, .size = 2}};
const struct ps2_driver ps2_keyboard_driver = {
    .ids = ids, .ids_size = 2, .driver = {.probe = ps2_keyboard_probe}};

bool ps2_keyboard_command(enum ps2_controller, uint8_t command) {
  if (!ps2_write_data(PS2_CONTROLLER_I8042, PS2_PORT_1, command)) {
    return false;
  }
  uint8_t response = 0;
  return ps2_read_output(PS2_CONTROLLER_I8042, &response) && response == 0xfa;
}

bool ps2_keyboard_send(enum ps2_controller, uint8_t command) {
  return ps2_write_data(PS2_CONTROLLER_I8042, PS2_PORT_1, command);
}

static void ps2_keyboard_handle_interrupt(struct interrupt_handler *handler,
                                          struct interrupt_frame *frame) {
  struct debug_context *debug = interrupt_handler_data(handler);
  uint8_t scan_code = 0;
  if (!ps2_read_output(PS2_CONTROLLER_I8042, &scan_code)) {
    LOG_ERROR(debug->log, "Unable to read scan code");
    return;
  }

  LOG_DEBUG(debug->log, "Received scan code 0x%02X", scan_code);
  interrupt_handler_eoi(handler);
}

int ps2_keyboard_probe(void *data) {
  struct ps2_driver_args *args = data;

  interrupt_handler_set(args->handler, ps2_keyboard_handle_interrupt,
                        args->debug);

  if (!ps2_keyboard_command(args->controller, 0xf4)) {
    return -1;
  }

  if (ps2_enable_irq(args->controller, args->port)) {
    return -1;
  }

  interrupt_handler_enable(args->handler);
  return 0;
}
