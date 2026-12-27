#ifndef CLEANX_WINDOWS_FILES_H
#define CLEANX_WINDOWS_FILES_H

#include <windows.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CX_DIR   1u
#define CX_FILE  2u
#define CX_LINK  3u
#define CX_MOUNT 4u

#define CX_TO_LIST   1u
#define CX_TO_REMOVE 2u

#define CX_FROM_START   1u
#define CX_WEIGH_RIGHTS 2u

#define CX_REMOVABLE    0x80000000u
#define CX_RIGHTS_KNOWN 0x40000000u

typedef struct {
    uint64_t disk, apparent, dev, ino;
    uint32_t links, kind, attributes, tag;
} CxStat;

typedef struct {
    CxStat   stat;
    uint32_t name_len, is_kept;
} CxRecord;

_Static_assert(sizeof(CxStat) == 48, "cleanx.windows.Stat");
_Static_assert(sizeof(CxRecord) == 56, "cleanx.windows records");

HANDLE  cx_handle(int32_t raw);
HANDLE  cx_reopen(HANDLE entry, ACCESS_MASK access);
int32_t cx_errno(DWORD error);
bool    cx_is_local(HANDLE entry);
int64_t cx_wide(const uint8_t *text, size_t len, WCHAR *out, size_t cap);
int64_t cx_narrow(const WCHAR *text, size_t len, uint8_t *out, size_t cap);
WCHAR  *cx_exact_path(const uint8_t *path, size_t len, int32_t *error);
int64_t cx_shown_path(const WCHAR *path, uint8_t *out, size_t cap);
int32_t cx_move_into(HANDLE entry, HANDLE folder, const WCHAR *name);

int32_t cleanx_win_open(int32_t parent, const uint8_t *name, size_t len, uint32_t how, int32_t *entry, CxStat *stat);

#endif
