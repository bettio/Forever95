/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

/*
 * FormatMessageA, which REGEDIT formats its messages with and Q80SHL
 * measured ("80:" below). The text comes from a string, a module's message
 * table or the system's; its inserts from the program's argument list, each
 * formatted as wvsprintfA formats it; and the result goes into the
 * program's buffer, or a block LocalAlloc gives it.
 */

#include "kernel32.h"

#include "format_message.h"
#include "libk.h"
#include "module_resources.h"
#include "process.h"
#include "thread.h"
#include "user_access.h"
#include "wsprintf.h"

#define FORMAT_MESSAGE_ALLOCATE_BUFFER 0x00000100U
#define FORMAT_MESSAGE_IGNORE_INSERTS 0x00000200U
#define FORMAT_MESSAGE_FROM_STRING 0x00000400U
#define FORMAT_MESSAGE_FROM_HMODULE 0x00000800U
#define FORMAT_MESSAGE_FROM_SYSTEM 0x00001000U
#define FORMAT_MESSAGE_ARGUMENT_ARRAY 0x00002000U
#define FORMAT_MESSAGE_MAX_WIDTH_MASK 0x000000FFU
#define LMEM_FIXED 0x0000U

/* The longest text, and the longest message made from it (PROVISIONAL: Windows 95's limits). */
#define MESSAGE_SIZE 4096U

/*
 * Where an insert's printf format is read from as the formatter reads a
 * program's memory: an address no program's memory ever has.
 */
#define FORMAT_ADDRESS 0xFFFFF000U
#define FORMAT_SIZE 34U

typedef struct InsertSource
{
    /* The address of the argument list's first DWORD, or 0 for none. */
    uint32_t list;
    /* The insert being formatted, whose value is the format's first argument. */
    uint32_t number;
    char format[FORMAT_SIZE];
} InsertSource;

static bool insert_argument(void *context, uint32_t index, uint32_t *value_out)
{
    const InsertSource *source = context;
    uint32_t number = source->number + index;

    return source->list != 0 && number >= 1 &&
           process_copy_in(value_out, (const void *) (uintptr_t) (source->list + (number - 1) * 4U),
                           sizeof(*value_out));
}

static bool insert_byte(void *context, uint32_t address, uint8_t *byte_out)
{
    const InsertSource *source = context;

    if (address >= FORMAT_ADDRESS && address - FORMAT_ADDRESS < sizeof(source->format)) {
        *byte_out = (uint8_t) source->format[address - FORMAT_ADDRESS];
        return true;
    }

    return process_copy_in(byte_out, (const void *) (uintptr_t) address, 1);
}

/* Each insert is its argument formatted as "%" and its format, as wvsprintfA would (80:476). */
static bool insert(void *context, uint32_t number, const char *format, char *out, uint32_t size,
                   uint32_t *length_out)
{
    InsertSource *source = context;
    uint32_t length = (uint32_t) strlen(format);
    WsprintfSource reader = {insert_argument, insert_byte, source};

    if (size < WSPRINTF_LIMIT + 1U || length + 2U > sizeof(source->format)) {
        return false;
    }
    source->number = number;
    source->format[0] = '%';
    memcpy(&source->format[1], format, length + 1U);

    return wsprintf_format(&reader, FORMAT_ADDRESS, out, length_out);
}

typedef struct ModuleTable
{
    uint32_t base;
} ModuleTable;

static bool table_bytes(void *context, uint32_t offset, void *out, uint32_t size)
{
    const ModuleTable *table = context;

    return process_copy_in(out, (const void *) (uintptr_t) (table->base + offset), size);
}

/* A module's message, from its RT_MESSAGETABLE 1; NULL is the program's own (PROVISIONAL). */
static bool module_text(uint32_t module, uint32_t id, char *out, uint32_t size)
{
    uint32_t instance = module != 0 ? module : process_image_base();
    PeResourceSource source;
    PeResourceName type = pe_resource_id(FORMAT_MESSAGE_TABLE_TYPE);
    PeResourceName name = pe_resource_id(FORMAT_MESSAGE_TABLE_NAME);
    PeResourceData data;

    if (!module_resources(instance, &source) ||
        pe_resource_find(&source, &type, &name, &data) != PeResourceFound) {
        return false;
    }

    ModuleTable table = {instance + data.rva};
    FormatMessageTable reader = {table_bytes, data.size, &table};

    return format_message_table_find(&reader, id, out, size);
}

/*
 * The text a request names, into @p out; the error to set when there is
 * none: the system's, or a module's then the system's, or the string given.
 * With no source named, the system's (PROVISIONAL).
 */
static uint32_t text_of(uint32_t flags, uint32_t source, uint32_t id, char *out)
{
    if ((flags & FORMAT_MESSAGE_FROM_STRING) != 0) {
        return process_user_string(out, MESSAGE_SIZE, (const char *) (uintptr_t) source) ==
                       UserAccessOk
                   ? ERROR_SUCCESS
                   : ERROR_INVALID_PARAMETER;
    }
    if ((flags & FORMAT_MESSAGE_FROM_HMODULE) != 0 && module_text(source, id, out, MESSAGE_SIZE)) {
        return ERROR_SUCCESS;
    }
    if ((flags & FORMAT_MESSAGE_FROM_HMODULE) == 0 || (flags & FORMAT_MESSAGE_FROM_SYSTEM) != 0) {
        const char *text = format_message_system(id);

        if (text != NULL) {
            memcpy(out, text, strlen(text) + 1U);
            return ERROR_SUCCESS;
        }
    }

    return ERROR_MR_MID_NOT_FOUND;
}

/*
 * The answer is the message's length; a message that cannot be made
 * answers 0 with the last error set, and one made leaves the last error
 * alone (80:476-488). The arguments are a pointer to a va_list, or with
 * FORMAT_MESSAGE_ARGUMENT_ARRAY the array of DWORDs itself. A buffer the
 * function allocates is LocalAlloc's, nSize bytes at least; one the program
 * gives that is too small answers 0 with ERROR_INSUFFICIENT_BUFFER. The
 * language asked for is not looked at. Errors other than none found are
 * PROVISIONAL.
 */
DWORD WINAPI k32_FormatMessageA(DWORD dwFlags, DWORD lpSource, DWORD dwMessageId,
                                DWORD dwLanguageId, DWORD lpBuffer, DWORD nSize, DWORD Arguments)
{
    static char text[MESSAGE_SIZE];
    static char message[MESSAGE_SIZE];
    static InsertSource source;
    FormatMessageInserts inserts = {insert, &source};
    uint32_t length = 0;
    uint32_t error;

    (void) dwLanguageId;

    error = text_of(dwFlags, lpSource, dwMessageId, text);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return 0;
    }

    source.list = Arguments;
    if (Arguments != 0 && (dwFlags & FORMAT_MESSAGE_ARGUMENT_ARRAY) == 0 &&
        !process_copy_in(&source.list, (const void *) (uintptr_t) Arguments, sizeof(source.list))) {
        source.list = 0;
    }

    if (!format_message(text, (dwFlags & FORMAT_MESSAGE_IGNORE_INSERTS) != 0 ? NULL : &inserts,
                        dwFlags & FORMAT_MESSAGE_MAX_WIDTH_MASK, message, sizeof(message),
                        &length)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    if ((dwFlags & FORMAT_MESSAGE_ALLOCATE_BUFFER) != 0) {
        uint32_t block = k32_LocalAlloc(LMEM_FIXED, nSize > length + 1U ? nSize : length + 1U);

        if (block == 0) {
            return 0;
        }
        if (!process_copy_out((void *) (uintptr_t) block, message, length + 1U) ||
            !process_copy_out((void *) (uintptr_t) lpBuffer, &block, sizeof(block))) {
            (void) k32_LocalFree(block);
            thread_set_last_error(ERROR_NOACCESS);
            return 0;
        }
        return length;
    }

    if (nSize < length + 1U) {
        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);
        return 0;
    }
    if (!process_copy_out((void *) (uintptr_t) lpBuffer, message, length + 1U)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    return length;
}
