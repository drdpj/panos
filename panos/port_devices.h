/* The devices for the printer and the serial port of the BBC Micro. */
#ifndef PORT_DEVICES_H
#define PORT_DEVICES_H

#include "device.h"

/* printer_device.c */
extern bool printer_is_added; /* until then, a new environment isn't told to it */
void Printer_Initialise(void);
void Printer_ChangeEnvironment(void);
result_t Printer_Driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                        uint32_t data_count, void *parameter);
result_t Printer_Stream(struct stream *stream, uint32_t function, uintptr_t argument);

/* serial_device.c */
void Serial_Initialise(void);
result_t Serial_Driver(uint32_t function, const char *name, uint32_t name_count, const char *data,
                       uint32_t data_count, void *parameter);
result_t Serial_Stream(struct stream *stream, uint32_t function, uintptr_t argument);

/* Starts both, and adds the devices "lp", "rawlp", "printer" and "rs423". In the original, Device
   adds them with the others. The names here are ours. (serial_device.c) */
void Ports_Start(void);
void Ports_Add(void);

#endif
