#pragma once

#if defined(RASPPI) && !defined(VFS)

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

extern "C" {
#include "fatfs/ff.h"
}

#ifndef EOF
#define EOF (-1)
#endif

typedef struct fatfs_FILE {
	FIL file;
} fatfs_FILE;

static inline BYTE fatfs_wrapper_mode_to_flags(const char *mode)
{
	if (!mode || !mode[0]) {
		return 0;
	}

	const bool plus = (strchr(mode, '+') != NULL);
	switch (mode[0]) {
		case 'r':
			return plus ? (FA_READ | FA_WRITE | FA_OPEN_EXISTING) : (FA_READ | FA_OPEN_EXISTING);
		case 'w':
			return plus ? (FA_READ | FA_WRITE | FA_CREATE_ALWAYS) : (FA_WRITE | FA_CREATE_ALWAYS);
		case 'a':
			return plus ? (FA_READ | FA_WRITE | FA_OPEN_APPEND) : (FA_WRITE | FA_OPEN_APPEND);
		default:
			return 0;
	}
}

static inline fatfs_FILE *fatfs_fopen(const char *path, const char *mode)
{
	if (!path || !mode) {
		return NULL;
	}

	BYTE flags = fatfs_wrapper_mode_to_flags(mode);
	if (!flags) {
		return NULL;
	}

	fatfs_FILE *stream = (fatfs_FILE *)malloc(sizeof(fatfs_FILE));
	if (!stream) {
		return NULL;
	}

	if (f_open(&stream->file, path, flags) != FR_OK) {
		free(stream);
		return NULL;
	}

	return stream;
}

static inline int fatfs_fclose(fatfs_FILE *stream)
{
	if (!stream) {
		return EOF;
	}
	int ret = (f_close(&stream->file) == FR_OK) ? 0 : EOF;
	free(stream);
	return ret;
}

static inline size_t fatfs_fread(void *ptr, size_t size, size_t nmemb, fatfs_FILE *stream)
{
	if (!ptr || !stream || size == 0 || nmemb == 0) {
		return 0;
	}

	const UINT to_read = (UINT)(size * nmemb);
	UINT bytes_read = 0;
	if (f_read(&stream->file, ptr, to_read, &bytes_read) != FR_OK) {
		return 0;
	}
	return (size_t)(bytes_read / size);
}

static inline size_t fatfs_fwrite(const void *ptr, size_t size, size_t nmemb, fatfs_FILE *stream)
{
	if (!ptr || !stream || size == 0 || nmemb == 0) {
		return 0;
	}

	const UINT to_write = (UINT)(size * nmemb);
	UINT bytes_written = 0;
	if (f_write(&stream->file, ptr, to_write, &bytes_written) != FR_OK) {
		return 0;
	}
	return (size_t)(bytes_written / size);
}

static inline int fatfs_fseek(fatfs_FILE *stream, long offset, int whence)
{
	if (!stream) {
		return EOF;
	}

	FSIZE_t base = 0;
	switch (whence) {
		case SEEK_SET:
			base = 0;
			break;
		case SEEK_CUR:
			base = f_tell(&stream->file);
			break;
		case SEEK_END:
			base = f_size(&stream->file);
			break;
		default:
			return EOF;
	}

	if (offset < 0 && (FSIZE_t)(-offset) > base) {
		return EOF;
	}

	const FSIZE_t target = (offset < 0) ? (base - (FSIZE_t)(-offset)) : (base + (FSIZE_t)offset);
	return (f_lseek(&stream->file, target) == FR_OK) ? 0 : EOF;
}

static inline long fatfs_ftell(fatfs_FILE *stream)
{
	if (!stream) {
		return -1;
	}
	return (long)f_tell(&stream->file);
}

static inline int fatfs_fflush(fatfs_FILE *stream)
{
	if (!stream) {
		return EOF;
	}
	return (f_sync(&stream->file) == FR_OK) ? 0 : EOF;
}

static inline char *fatfs_fgets(char *s, int size, fatfs_FILE *stream)
{
	if (!s || size <= 0 || !stream) {
		return NULL;
	}

	int i = 0;
	while (i < size - 1) {
		char ch;
		UINT br = 0;
		if (f_read(&stream->file, &ch, 1, &br) != FR_OK || br == 0) {
			break;
		}
		s[i++] = ch;
		if (ch == '\n') {
			break;
		}
	}

	if (i == 0) {
		return NULL;
	}
	s[i] = '\0';
	return s;
}

static inline int fatfs_fputs(const char *s, fatfs_FILE *stream)
{
	if (!s || !stream) {
		return EOF;
	}
	const size_t len = strlen(s);
	return (fatfs_fwrite(s, 1, len, stream) == len) ? 0 : EOF;
}

#if defined(FATFS_WRAPPER_REPLACE_STDIO)
#define FILE fatfs_FILE
#define fopen fatfs_fopen
#define fclose fatfs_fclose
#define fread fatfs_fread
#define fwrite fatfs_fwrite
#define fseek fatfs_fseek
#define ftell fatfs_ftell
#define fflush fatfs_fflush
#define fgets fatfs_fgets
#define fputs fatfs_fputs
#endif

#endif
