#pragma once

#include <debug/context.h>
#include <drivers/driver.h>

#include <interrupts.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct ps2_id {
  uint8_t id[2];
  size_t size;
};

struct ps2_driver {
  struct ps2_id *ids;
  size_t ids_size;
  struct driver driver;
};

enum ps2_controller { PS2_CONTROLLER_I8042 };
enum ps2_port { PS2_PORT_1, PS2_PORT_2 };

struct ps2_driver_args {
  enum ps2_controller controller;
  enum ps2_port port;
  struct interrupt_handler *handler;
  struct debug_context *debug;
};

bool ps2_wait_input_empty(enum ps2_controller controller);
bool ps2_read_output(enum ps2_controller controller, uint8_t *value);
bool ps2_write_command(enum ps2_controller controller, uint8_t command);
bool ps2_write_data(enum ps2_controller controller, enum ps2_port port,
                    uint8_t data);
bool ps2_read_command_byte(enum ps2_controller controller,
                           uint8_t *command_byte);
bool ps2_write_command_byte(enum ps2_controller controller,
                            uint8_t command_byte);
bool ps2_flush_output(enum ps2_controller controller);
int ps2_probe(enum ps2_controller controller, struct debug_context *debug);
int ps2_enable_irq(enum ps2_controller controller, enum ps2_port port);
