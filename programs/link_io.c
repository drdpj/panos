/* Panos's procedures for streams and devices. link.h explains these files. */
#include "link.h"
#include "../panos/io.h"
#include "running_private.h"

/* ---- IO ---- */

VALUE(find_input, IO_FindInput(P(0), a[1]))
VALUE(x_find_input, IO_XFindInput(P(0), a[1]))
VALUE(find_output, IO_FindOutput(P(0), a[1]))
VALUE(x_find_output, IO_XFindOutput(P(0), a[1]))
VALUE(find_update, IO_FindUpdate(P(0), a[1]))
VALUE(x_find_update, IO_XFindUpdate(P(0), a[1]))
VALUE(close_stream, IO_CloseStream(a[0]))
ACTION(x_close_stream, IO_XCloseStream(a[0]))
VALUE(select_input, IO_SelectInput(a[0]))
ACTION(x_select_input, IO_XSelectInput(a[0]))
VALUE(select_output, IO_SelectOutput(a[0]))
ACTION(x_select_output, IO_XSelectOutput(a[0]))
VALUE(select_update, IO_SelectUpdate(a[0]))
ACTION(x_select_update, IO_XSelectUpdate(a[0]))
VALUE(set_error_stream, IO_SetErrorStream(a[0]))
ACTION(x_set_error_stream, IO_XSetErrorStream(a[0]))
VALUE(set_control_stream, IO_SetControlStream(a[0]))
ACTION(x_set_control_stream, IO_XSetControlStream(a[0]))
VALUE(input_stream, IO_InputStream())
VALUE(x_input_stream, IO_XInputStream())
VALUE(output_stream, IO_OutputStream())
VALUE(x_output_stream, IO_XOutputStream())
VALUE(error_stream, IO_ErrorStream())
VALUE(x_error_stream, IO_XErrorStream())
VALUE(control_stream, IO_ControlStream())
VALUE(x_control_stream, IO_XControlStream())
VALUE(write_byte, IO_WriteByte(a[0]))
ACTION(x_write_byte, IO_XWriteByte(a[0]))
VALUE(read_byte, IO_ReadByte())
VALUE(x_read_byte, IO_XReadByte())
VALUE(current_byte, IO_CurrentByte())
VALUE(x_current_byte, IO_XCurrentByte())
VALUE(block_read, IO_BlockRead(P(0), a[1], P(2)))
VALUE(x_block_read, IO_XBlockRead(a[0], P(1)))
VALUE(block_write, IO_BlockWrite(P(0), a[1], P(2)))
ACTION(x_block_write, IO_XBlockWrite(a[0], P(1)))
VALUE(s_write_byte, IO_SWriteByte(a[0], a[1]))
ACTION(x_s_write_byte, IO_XSWriteByte(a[0], a[1]))
VALUE(s_read_byte, IO_SReadByte(a[0]))
VALUE(x_s_read_byte, IO_XSReadByte(a[0]))
VALUE(s_current_byte, IO_SCurrentByte(a[0]))
VALUE(x_s_current_byte, IO_XSCurrentByte(a[0]))
VALUE(s_block_read, IO_SBlockRead(P(0), a[1], a[2], P(3)))
VALUE(x_s_block_read, IO_XSBlockRead(a[0], a[1], P(2)))
VALUE(s_block_write, IO_SBlockWrite(P(0), a[1], a[2], P(3)))
ACTION(x_s_block_write, IO_XSBlockWrite(a[0], a[1], P(2)))
VALUE(get_file_offset, IO_GetFileOffset(P(0), a[1]))
VALUE(x_get_file_offset, IO_XGetFileOffset(a[0]))
VALUE(set_file_offset, IO_SetFileOffset(a[0], a[1]))
ACTION(x_set_file_offset, IO_XSetFileOffset(a[0], a[1]))
VALUE(bytes_outstanding, IO_BytesOutstanding(P(0), a[1]))
VALUE(x_bytes_outstanding, IO_XBytesOutstanding(a[0]))
VALUE(end_of_file, IO_EndOfFile(a[0]))
VALUE(x_end_of_file, IO_XEndOfFile(a[0]))
VALUE(flush_output, IO_FlushOutput())
ACTION(x_flush_output, IO_XFlushOutput())
VALUE(s_flush_output, IO_SFlushOutput(a[0]))
ACTION(x_s_flush_output, IO_XSFlushOutput(a[0]))
VALUE(device_type, IO_DeviceType(P(0), P(1), a[2]))
ACTION(x_device_type, IO_XDeviceType(P(0), P(1), a[2]))
VALUE(full_device_type, IO_FullDeviceType(P(0), P(1), a[2]))
ACTION(x_full_device_type, IO_XFullDeviceType(P(0), P(1), a[2]))
VALUE(stream_type, IO_StreamType(P(0), a[1]))
ACTION(x_stream_type, IO_XStreamType(P(0), a[1]))
VALUE(full_stream_type, IO_FullStreamType(P(0), a[1]))
ACTION(x_full_stream_type, IO_XFullStreamType(P(0), a[1]))
VALUE(set_tabs, IO_SetTabs(P(0), a[1]))
ACTION(x_set_tabs, IO_XSetTabs(P(0), a[1]))
VALUE(get_tabs, IO_GetTabs(P(0), a[1], P(2)))
VALUE(x_get_tabs, IO_XGetTabs(P(0), a[1]))
VALUE(add_device, IO_AddDevice(P(0), a[1], running_driver(a[2])))
ACTION(x_add_device, IO_XAddDevice(P(0), a[1], running_driver(a[2])))
VALUE(remove_device, IO_RemoveDevice(P(0), a[1]))
ACTION(x_remove_device, IO_XRemoveDevice(P(0), a[1]))

static const struct link_procedure io_procedures[] = {
    {"FindInput", {find_input, 2}, {x_find_input, 2}},
    {"FindOutput", {find_output, 2}, {x_find_output, 2}},
    {"FindUpdate", {find_update, 2}, {x_find_update, 2}},
    {"CloseStream", {close_stream, 1}, {x_close_stream, 1}},
    {"SelectInput", {select_input, 1}, {x_select_input, 1}},
    {"SelectOutput", {select_output, 1}, {x_select_output, 1}},
    {"SelectUpdate", {select_update, 1}, {x_select_update, 1}},
    {"SetErrorStream", {set_error_stream, 1}, {x_set_error_stream, 1}},
    {"SetControlStream", {set_control_stream, 1}, {x_set_control_stream, 1}},
    {"InputStream", {input_stream, 0}, {x_input_stream, 0}},
    {"OutputStream", {output_stream, 0}, {x_output_stream, 0}},
    {"ErrorStream", {error_stream, 0}, {x_error_stream, 0}},
    {"ControlStream", {control_stream, 0}, {x_control_stream, 0}},
    {"WriteByte", {write_byte, 1}, {x_write_byte, 1}},
    {"ReadByte", {read_byte, 0}, {x_read_byte, 0}},
    {"CurrentByte", {current_byte, 0}, {x_current_byte, 0}},
    {"BlockRead", {block_read, 3}, {x_block_read, 2}},
    {"BlockWrite", {block_write, 3}, {x_block_write, 2}},
    {"SWriteByte", {s_write_byte, 2}, {x_s_write_byte, 2}},
    {"SReadByte", {s_read_byte, 1}, {x_s_read_byte, 1}},
    {"SCurrentByte", {s_current_byte, 1}, {x_s_current_byte, 1}},
    {"SBlockRead", {s_block_read, 4}, {x_s_block_read, 3}},
    {"SBlockWrite", {s_block_write, 4}, {x_s_block_write, 3}},
    {"GetFileOffset", {get_file_offset, 2}, {x_get_file_offset, 1}},
    {"SetFileOffset", {set_file_offset, 2}, {x_set_file_offset, 2}},
    {"BytesOutstanding", {bytes_outstanding, 2}, {x_bytes_outstanding, 1}},
    {"EndOfFile", {end_of_file, 1}, {x_end_of_file, 1}},
    {"FlushOutput", {flush_output, 0}, {x_flush_output, 0}},
    {"SFlushOutput", {s_flush_output, 1}, {x_s_flush_output, 1}},
    {"DeviceType", {device_type, 3}, {x_device_type, 3}},
    {"FullDeviceType", {full_device_type, 3}, {x_full_device_type, 3}},
    {"StreamType", {stream_type, 2}, {x_stream_type, 2}},
    {"FullStreamType", {full_stream_type, 2}, {x_full_stream_type, 2}},
    {"SetTabs", {set_tabs, 2}, {x_set_tabs, 2}},
    {"GetTabs", {get_tabs, 3}, {x_get_tabs, 2}},
    {"AddDevice", {add_device, 3}, {x_add_device, 3}},
    {"RemoveDevice", {remove_device, 2}, {x_remove_device, 2}},
};

static const struct link_module modules[] = {
    LINK_MODULE("IO", io_procedures),
};

const struct link_file link_io = LINK_FILE(modules);
