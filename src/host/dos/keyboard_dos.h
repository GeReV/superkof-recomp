/* keyboard_dos.h: the PC's keyboard interrupt. While it is ours, the BIOS and DOS get no keys. */
#ifndef SUPERKOF_HOST_DOS_KEYBOARD_DOS_H
#define SUPERKOF_HOST_DOS_KEYBOARD_DOS_H

#include <stdbool.h>

#include "host/host.h"

void keyboard_dos_start(void);
void keyboard_dos_stop(void); /* does nothing if it was not started */
bool keyboard_dos_take(struct host_event *event);

#endif
