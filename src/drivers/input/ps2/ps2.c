#include <array_utilites.h>
#include <asm/io.h>
#include <debug/context.h>
#include <drivers/input/ps2/drivers.h>
#include <drivers/input/ps2/keyboard.h>
#include <drivers/input/ps2/ps2.h>
#include <interrupts.h>
#include <stddef.h>
#include <stdint.h>

#define PS2_DATA_PORT 0x60
#define PS2_STATUS_PORT 0x64
#define PS2_COMMAND_PORT 0x64
#define PS2_WAIT_LIMIT 100000

bool ps2_wait_input_empty(enum ps2_controller) {
  for (size_t i = 0; i < PS2_WAIT_LIMIT; ++i) {
    if (!(inb(PS2_STATUS_PORT) & 0x02)) {
      return true;
    }
  }
  return false;
}

bool ps2_read_output(enum ps2_controller, uint8_t *value) {
  for (size_t i = 0; i < PS2_WAIT_LIMIT; ++i) {
    if (inb(PS2_STATUS_PORT) & 0x01) {
      uint8_t data = inb(PS2_DATA_PORT);

      if (value) {
        *value = data;
      }

      return true;
    }
  }
  return false;
}

bool ps2_write_command(enum ps2_controller, uint8_t command) {
  if (!ps2_wait_input_empty(PS2_CONTROLLER_I8042)) {
    return false;
  }
  outb(PS2_COMMAND_PORT, command);
  return true;
}

bool ps2_write_data(enum ps2_controller, enum ps2_port port, uint8_t data) {
  if (port == PS2_PORT_2 && !ps2_write_command(PS2_CONTROLLER_I8042, 0xd4)) {
    return false;
  }

  if (!ps2_wait_input_empty(PS2_CONTROLLER_I8042)) {
    return false;
  }
  outb(PS2_DATA_PORT, data);
  return true;
}

bool ps2_read_command_byte(enum ps2_controller, uint8_t *command_byte) {
  return ps2_write_command(PS2_CONTROLLER_I8042, 0x20) &&
         ps2_read_output(PS2_CONTROLLER_I8042, command_byte);
}

bool ps2_write_command_byte(enum ps2_controller, uint8_t command_byte) {
  return ps2_write_command(PS2_CONTROLLER_I8042, 0x60) &&
         ps2_write_data(PS2_CONTROLLER_I8042, PS2_PORT_1, command_byte);
}

bool ps2_flush_output(enum ps2_controller) {
  for (size_t i = 0; i < PS2_WAIT_LIMIT; ++i) {
    if (!(inb(PS2_STATUS_PORT) & 0x01)) {
      return true;
    }
    (void)inb(PS2_DATA_PORT);
  }
  return !(inb(PS2_STATUS_PORT) & 0x01);
}

static bool ps2_reset_device(enum ps2_port port) {
  uint8_t first;
  uint8_t second;

  if (!ps2_write_data(PS2_CONTROLLER_I8042, port, 0xff)) {
    return false;
  }

  if (!ps2_read_output(PS2_CONTROLLER_I8042, &first) ||
      !ps2_read_output(PS2_CONTROLLER_I8042, &second)) {
    return false;
  }

  ps2_read_output(PS2_CONTROLLER_I8042, nullptr);
  return (first == 0xfa && second == 0xaa) || (first == 0xaa && second == 0xfa);
}

static bool ps2_identify_device(enum ps2_port port, struct ps2_id *id) {
  uint8_t response = 0;

  if (!ps2_write_data(PS2_CONTROLLER_I8042, port, 0xf5)) {
    return false;
  }

  if (!ps2_read_output(PS2_CONTROLLER_I8042, &response)) {
    return false;
  }

  if (response != 0xfa) {
    return false;
  }

  if (!ps2_write_data(PS2_CONTROLLER_I8042, port, 0xf2) ||
      !ps2_read_output(PS2_CONTROLLER_I8042, &response) || response != 0xfa) {
    return false;
  }

  if (ps2_read_output(PS2_CONTROLLER_I8042, &id->id[0])) {
    id->size = 1;

    if (ps2_read_output(PS2_CONTROLLER_I8042, &id->id[1])) {
      id->size = 2;
    }
  }

  return true;
}

static const struct ps2_driver *ps2_find_driver(const struct ps2_id *id) {
  for (size_t i = 0; ARRAY_SIZE(ps2_drivers); ++i) {
    const struct ps2_driver *driver = &ps2_drivers[i];
    for (size_t j = 0; j < driver->ids_size; ++j) {
      const struct ps2_id *driver_id = &driver->ids[j];
      if (driver_id->size != id->size) {
        continue;
      }

      if (driver_id->size == 0) {
        return driver;
      }

      if (driver_id->id[0] == id->id[0]) {
        if (driver_id->size == 1) {
          return driver;
        }
      } else {
        continue;
      }

      if (driver_id->id[1] == id->id[1]) {
        return driver;
      }
    }
  }
  return nullptr;
}

static bool ps2_probe_port(enum ps2_port port, struct debug_context *debug) {
  uint8_t response = 0;
  const uint8_t test_command = port == PS2_PORT_1 ? 0xab : 0xa9;
  if (!ps2_write_command(PS2_CONTROLLER_I8042, test_command) ||
      !ps2_read_output(PS2_CONTROLLER_I8042, &response) || response != 0) {
    return false;
  }

  if (!ps2_write_command(PS2_CONTROLLER_I8042, 0xa9) ||
      !ps2_read_output(PS2_CONTROLLER_I8042, &response) || response != 0) {
    return false;
  }

  const uint8_t enable_command = port == PS2_PORT_1 ? 0xae : 0xa8;
  if (!ps2_write_command(PS2_CONTROLLER_I8042, enable_command)) {
    return false;
  }

  if (!ps2_reset_device(port)) {
    return false;
  }

  struct ps2_id id = {};
  if (!ps2_identify_device(port, &id)) {
    return false;
  }

  const struct ps2_driver *driver = ps2_find_driver(&id);
  if (!driver) {
    return false;
  }

  const uint8_t irq = port == PS2_PORT_1 ? 1 : 12;
  struct interrupt_handler *handler = interrupts_register_irq(irq);
  if (!handler) {
    return false;
  }

  struct ps2_driver_args args = {
      .port = port, .handler = handler, .debug = debug};
  if (driver->driver.probe(&args)) {
    return false;
  }

  return true;
}

int ps2_probe(enum ps2_controller, struct debug_context *debug) {
  if (!ps2_write_command(PS2_CONTROLLER_I8042, 0xad)) {
    return -1;
  }
  if (!ps2_write_command(PS2_CONTROLLER_I8042, 0xa7)) {
    return -1;
  }
  if (!ps2_flush_output(PS2_CONTROLLER_I8042)) {
    return -1;
  }

  uint8_t command_byte = 0;
  if (!ps2_read_command_byte(PS2_CONTROLLER_I8042, &command_byte)) {
    return -1;
  }

  command_byte &= ~(1 | 1 << 4 | 1 << 6);
  if (!ps2_write_command_byte(PS2_CONTROLLER_I8042, command_byte)) {
    return -1;
  }

  // selftest
  if (!ps2_write_command(PS2_CONTROLLER_I8042, 0xaa)) {
    return -1;
  }

  uint8_t response = 0;
  if (!ps2_read_output(PS2_CONTROLLER_I8042, &response) || response != 0x55) {
    return -1;
  }

  // the controller self-test may have reset its configuration.
  if (!ps2_write_command_byte(PS2_CONTROLLER_I8042, command_byte)) {
    return -1;
  }

  // checking if dual channel
  if (!ps2_write_command(PS2_CONTROLLER_I8042, 0xa8) ||
      !ps2_read_command_byte(PS2_CONTROLLER_I8042, &command_byte)) {
    return -1;
  }

  const bool dual_channel = !(command_byte & (1 << 5));
  if (dual_channel) {
    if (!ps2_write_command(PS2_CONTROLLER_I8042, 0xa7)) {
      return -1;
    }

    command_byte &= ~(1 << 1 | 1 << 5);
    if (!ps2_write_command_byte(PS2_CONTROLLER_I8042, command_byte)) {
      return -1;
    }
  }

  const bool first_port_ok = ps2_probe_port(PS2_PORT_1, debug);
  const bool second_port_ok = dual_channel && ps2_probe_port(PS2_PORT_2, debug);
  if (!first_port_ok && !second_port_ok) {
    return -1;
  }

  return 0;
}

int ps2_enable_irq(enum ps2_controller, enum ps2_port port) {
  uint8_t command_byte = 0;
  if (!ps2_read_command_byte(PS2_CONTROLLER_I8042, &command_byte)) {
    return -1;
  }

  command_byte |= 1 << (port == PS2_PORT_1 ? 0 : 1);
  if (!ps2_write_command_byte(PS2_CONTROLLER_I8042, command_byte)) {
    return -1;
  }

  return 0;
}
