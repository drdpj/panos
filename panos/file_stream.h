/* Streams on files. A driver opens a file, and File_OpenStream makes a stream for it. */
#ifndef FILE_STREAM_H
#define FILE_STREAM_H

#include "device.h"

/* file_stream.c */
result_t File_OpenStream(struct stream *stream, uint32_t mode, uint32_t file);
result_t File_Stream(struct stream *stream, uint32_t function, uintptr_t argument);

/* The rest is only for the files of the stream itself. The names are ours. */

/* file_buffer.c */
result_t FileStream_WrongOperation(void);
result_t FileStream_EndOfFile(struct stream *stream);
bool FileStream_IsWhole(const struct stream *stream);
bool FileStream_NewBuffer(struct stream_buffer *buffer, uint32_t size);
result_t FileStream_Fill(struct stream *stream);
result_t FileStream_Empty(struct stream *stream, bool refill);

/* file_transfer.c */
result_t FileStream_ReadByte(struct stream *stream, bool take);
result_t FileStream_WriteByte(struct stream *stream, uint8_t byte);
result_t FileStream_ReadBlock(struct stream *stream, uint8_t *to);
result_t FileStream_WriteBlock(struct stream *stream, const uint8_t *from);

#endif
