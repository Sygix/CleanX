#include <windows.h>
#include <winternl.h>
#include <winioctl.h>
#include <errno.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "files.h"

#define NT_OPEN                0x00000001u
#define NT_SYNCHRONOUS         0x00000020u
#define NT_BACKUP_INTENT       0x00004000u
#define NT_OPEN_REPARSE_POINT  0x00200000u
#define NT_OPEN_NO_RECALL      0x00400000u
#define NT_FILE_STAT           68
#define NT_FILE_RENAME         10
#define NT_VOLUME_DEVICE       4
#define NT_REMOTE_DEVICE       0x00000010u
#define MARKS_OF_FORMER_PLACE  (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)
#define MOST_LISTINGS          4
#define TOP_OF_DISK            (UINT64_MAX - 1)

typedef struct {
    LARGE_INTEGER id, created, accessed, written, changed, allocated, size;
    ULONG         attributes, tag, links;
    ACCESS_MASK   access;
} StatInfo;

typedef struct {
    ULONG  tag;
    USHORT length, reserved;
    USHORT target_at, target_len, shown_at, shown_len;
    WCHAR  text[1];
} MountPointData;

typedef struct {
    ULONG type, traits;
} VolumeDevice;

typedef struct {
    BOOLEAN replace;
    HANDLE  root;
    ULONG   name_len;
    WCHAR   name[1];
} RenameInfo;

typedef NTSTATUS(NTAPI *QueryByName)(POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK, PVOID, ULONG, int);

#ifndef __MINGW32__
#pragma comment(linker, "/include:memchr")
#pragma comment(linker, "/include:strstr")
#pragma comment(linker, "/include:wcschr")
#pragma comment(linker, "/include:wcsrchr")
__declspec(dllimport) NTSTATUS NTAPI NtQueryInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, int);
__declspec(dllimport) NTSTATUS NTAPI NtQueryVolumeInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, int);
__declspec(dllimport) NTSTATUS NTAPI NtSetInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, int);
#endif

static INIT_ONCE   found_once = INIT_ONCE_STATIC_INIT;
static QueryByName query_by_name;

static BOOL CALLBACK find_calls(PINIT_ONCE once, PVOID arg, PVOID *context) {
    (void)once; (void)arg; (void)context;
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll) query_by_name = (QueryByName)(void *)GetProcAddress(ntdll, "NtQueryInformationByName");
    return TRUE;
}

HANDLE cx_handle(int32_t raw) { return (HANDLE)(intptr_t)raw; }

static int32_t raw_of(HANDLE h) { return (int32_t)(intptr_t)h; }

int32_t cx_errno(DWORD error) {
    switch (error) {
        case ERROR_SUCCESS: return 0;
        case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: case ERROR_INVALID_NAME: case ERROR_INVALID_DRIVE:
        case ERROR_BAD_PATHNAME: case ERROR_BAD_NETPATH: case ERROR_BAD_NET_NAME: case ERROR_DELETE_PENDING: return ENOENT;
        case ERROR_ACCESS_DENIED: case ERROR_PRIVILEGE_NOT_HELD: case ERROR_CANT_ACCESS_FILE: return EACCES;
        case ERROR_WRITE_PROTECT: return EROFS;
        case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: case ERROR_USER_MAPPED_FILE: case ERROR_BUSY: return EBUSY;
        case ERROR_ALREADY_EXISTS: case ERROR_FILE_EXISTS: return EEXIST;
        case ERROR_NOT_SAME_DEVICE: return EXDEV;
        case ERROR_DIR_NOT_EMPTY: return ENOTEMPTY;
        case ERROR_DIRECTORY: return ENOTDIR;
        case ERROR_NOT_SUPPORTED: case ERROR_INVALID_FUNCTION: return ENOTSUP;
        case ERROR_NOT_ENOUGH_MEMORY: case ERROR_OUTOFMEMORY: return ENOMEM;
        case ERROR_TOO_MANY_OPEN_FILES: return EMFILE;
        case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL: return ENOSPC;
        case ERROR_FILENAME_EXCED_RANGE: case ERROR_BUFFER_OVERFLOW: return ENAMETOOLONG;
        case ERROR_INVALID_PARAMETER: return EINVAL;
        case ERROR_NOT_READY: return ENODEV;
        case ERROR_CANT_RESOLVE_FILENAME: return ELOOP;
        default: return EIO;
    }
}

static int32_t errno_of(NTSTATUS status) { return NT_SUCCESS(status) ? 0 : cx_errno(RtlNtStatusToDosError(status)); }

int64_t cx_wide(const uint8_t *text, size_t len, WCHAR *out, size_t cap) {
    size_t n = 0;
    for (size_t at = 0; at < len;) {
        uint32_t c = text[at];
        size_t more = c < 0x80 ? 0 : c >= 0xF0 && c < 0xF5 ? 3 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xC2 && c < 0xE0 ? 1 : 4;
        if (c == 0 || more == 4 || at + more >= len) return -EINVAL;
        if (more) c &= 0x3Fu >> more;
        for (size_t i = 1; i <= more; i++) {
            if ((text[at + i] & 0xC0) != 0x80) return -EINVAL;
            c = c << 6 | (text[at + i] & 0x3Fu);
        }
        if ((more == 2 && c < 0x800) || (more == 3 && (c < 0x10000 || c > 0x10FFFF))) return -EINVAL;
        at += more + 1;
        if (n + 3 > cap) return -ENAMETOOLONG;
        if (c >= 0x10000) {
            out[n++] = (WCHAR)(0xD7C0 + (c >> 10));
            out[n++] = (WCHAR)(0xDC00 + (c & 0x3FF));
        } else {
            out[n++] = (WCHAR)c;
        }
    }
    out[n] = 0;
    return (int64_t)n;
}

int64_t cx_narrow(const WCHAR *text, size_t len, uint8_t *out, size_t cap) {
    size_t n = 0;
    for (size_t at = 0; at < len; at++) {
        uint32_t c = text[at];
        if (c >= 0xD800 && c < 0xDC00 && at + 1 < len && text[at + 1] >= 0xDC00 && text[at + 1] < 0xE000) {
            c = 0x10000 + ((c - 0xD800) << 10) + (text[++at] - 0xDC00u);
        }
        size_t more = c < 0x80 ? 0 : c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
        if (n + more + 1 > cap) return -ENAMETOOLONG;
        static const uint8_t lead[4] = { 0, 0xC0, 0xE0, 0xF0 };
        out[n] = (uint8_t)(lead[more] | c >> (6 * more));
        for (size_t i = 1; i <= more; i++) out[n + i] = (uint8_t)(0x80 | (c >> (6 * (more - i)) & 0x3F));
        n += more + 1;
    }
    return (int64_t)n;
}

static bool is_drive(const WCHAR *path) {
    return ((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z')) && path[1] == L':';
}

WCHAR *cx_exact_path(const uint8_t *path, size_t len, int32_t *error) {
    WCHAR *out = malloc((CX_WIDE_CAP + 8) * sizeof(WCHAR));
    if (!out) { *error = ENOMEM; return NULL; }
    WCHAR *body = out + 8;
    int64_t n = cx_wide(path, len, body, CX_WIDE_CAP - 8);
    *error = n < 0 ? (int32_t)-n : EINVAL;
    if (n < 3) goto refused;
    for (int64_t i = 0; i < n; i++) if (body[i] == L'/') body[i] = L'\\';
    bool on_share = body[0] == L'\\' && body[1] == L'\\' && body[2] != L'?' && body[2] != L'.' && body[2] != L'\\';
    if (!on_share && !(is_drive(body) && body[2] == L'\\')) goto refused;
    for (int64_t i = 2; i < n; i++) {
        if (body[i] == L':') goto refused;
        if (body[i] != L'.' || body[i - 1] != L'\\') continue;
        int64_t end = i + (body[i + 1] == L'.' ? 2 : 1);
        if (body[end] == 0 || body[end] == L'\\') goto refused;
    }
    *error = 0;
    const WCHAR *prefix = on_share ? L"\\\\?\\UNC" : L"\\\\?\\";
    const WCHAR *from = on_share ? body + 1 : body;
    size_t before = wcslen(prefix);
    memmove(out + before, from, (wcslen(from) + 1) * sizeof(WCHAR));
    memcpy(out, prefix, before * sizeof(WCHAR));
    return out;
refused:
    free(out);
    return NULL;
}

static WCHAR *asked_path(const uint8_t *path, size_t len, int32_t *error) {
    WCHAR *text = malloc(CX_WIDE_CAP * sizeof(WCHAR));
    WCHAR *full = malloc(CX_WIDE_CAP * sizeof(WCHAR));
    uint8_t *plain = malloc(CX_WIDE_CAP * 3);
    WCHAR *out = NULL;
    *error = ENOMEM;
    if (text && full && plain) {
        int64_t n = cx_wide(path, len, text, CX_WIDE_CAP - 2);
        *error = n < 0 ? (int32_t)-n : 0;
        if (n == 2 && is_drive(text)) { text[2] = L'\\'; text[3] = 0; }
        const WCHAR *start = n > 6 && wcsncmp(text, L"\\\\?\\", 4) == 0 && is_drive(text + 4) ? text + 4 : text;
        if (n == 0) *error = ENOENT;
        DWORD got = *error ? 0 : GetFullPathNameW(start, CX_WIDE_CAP, full, NULL);
        if (!*error && (got == 0 || got >= CX_WIDE_CAP)) *error = got ? ENAMETOOLONG : cx_errno(GetLastError());
        if (!*error) {
            int64_t bytes = cx_narrow(full, got, plain, CX_WIDE_CAP * 3);
            out = bytes < 0 ? NULL : cx_exact_path(plain, (size_t)bytes, error);
        }
    }
    free(text); free(full); free(plain);
    return out;
}

static DWORD final_path(HANDLE h, WCHAR *out) {
    DWORD n = GetFinalPathNameByHandleW(h, out, CX_WIDE_CAP, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (n == 0) n = GetFinalPathNameByHandleW(h, out, CX_WIDE_CAP, FILE_NAME_OPENED | VOLUME_NAME_DOS);
    return n < CX_WIDE_CAP ? n : 0;
}

static void name_by_drive(const WCHAR *asked, WCHAR *found) {
    if (wcsncmp(found, L"\\\\?\\UNC\\", 8) != 0 || !is_drive(asked + 4)) return;
    WCHAR drive[8] = { L'\\', L'\\', L'?', L'\\', asked[4], L':', L'\\', 0 };
    HANDLE h = CreateFileW(drive, FILE_READ_ATTRIBUTES, CX_SHARE_ALL, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    WCHAR *share = malloc(CX_WIDE_CAP * sizeof(WCHAR));
    DWORD n = share ? final_path(h, share) : 0;
    CloseHandle(h);
    if (n && share[n - 1] == L'\\') share[--n] = 0;
    if (n && _wcsnicmp(found, share, n) == 0 && (found[n] == 0 || found[n] == L'\\')) {
        size_t rest = wcslen(found + n);
        memmove(found + 6, found + n, (rest + 1) * sizeof(WCHAR));
        memcpy(found, drive, 6 * sizeof(WCHAR));
        if (rest == 0) { found[6] = L'\\'; found[7] = 0; }
    }
    free(share);
}

int64_t cx_shown_path(const WCHAR *path, uint8_t *out, size_t cap) {
    const WCHAR *from = path;
    size_t start = 0;
    if (wcsncmp(path, L"\\\\?\\UNC\\", 8) == 0) {
        if (cap < 1) return -ENAMETOOLONG;
        out[start++] = '/';
        from = path + 7;
    } else if (wcsncmp(path, L"\\\\?\\", 4) == 0) {
        from = path + 4;
    }
    int64_t n = cx_narrow(from, wcslen(from), out + start, cap - start);
    if (n < 0) return n;
    n += (int64_t)start;
    for (int64_t i = 0; i < n; i++) if (out[i] == '\\') out[i] = '/';
    return n;
}

static size_t bare_len(const WCHAR *path) {
    size_t n = wcslen(path);
    while (n > 7 && path[n - 1] == L'\\') n--;
    return n;
}

static bool is_same_path(const WCHAR *a, const WCHAR *b) {
    size_t n = bare_len(a);
    return n == bare_len(b) && CompareStringOrdinal(a, (int)n, b, (int)n, TRUE) == CSTR_EQUAL;
}

int32_t cx_open_below(HANDLE parent, const WCHAR *name, USHORT bytes, ACCESS_MASK access, HANDLE *entry) {
    UNICODE_STRING text = { bytes, bytes, (PWSTR)name };
    OBJECT_ATTRIBUTES object;
    InitializeObjectAttributes(&object, &text, OBJ_CASE_INSENSITIVE, parent, NULL);
    IO_STATUS_BLOCK io;
    ULONG how = NT_SYNCHRONOUS | NT_BACKUP_INTENT | NT_OPEN_REPARSE_POINT | NT_OPEN_NO_RECALL;
    return errno_of(NtCreateFile(entry, access | SYNCHRONIZE, &object, &io, NULL, 0, CX_SHARE_ALL, NT_OPEN, how, NULL, 0));
}

bool cx_is_local(HANDLE entry) {
    VolumeDevice device;
    IO_STATUS_BLOCK io;
    if (!NT_SUCCESS(NtQueryVolumeInformationFile(entry, &io, &device, sizeof device, NT_VOLUME_DEVICE))) return false;
    return device.type != FILE_DEVICE_NETWORK_FILE_SYSTEM && !(device.traits & NT_REMOTE_DEVICE);
}

static bool is_usable_id(uint64_t id) { return id != 0 && id != UINT64_MAX; }

static bool long_identity(HANDLE h, uint64_t *volume, uint64_t *id) {
    FILE_ID_INFO info;
    if (!GetFileInformationByHandleEx(h, FileIdInfo, &info, sizeof info)) return false;
    uint64_t part[2];
    memcpy(part, info.FileId.Identifier, sizeof part);
    *volume = info.VolumeSerialNumber;
    *id = part[1] ? part[0] ^ (part[1] * 0x9E3779B97F4A7C15uLL) : part[0];
    return true;
}

static bool volume_of(HANDLE h, uint64_t *volume) {
    uint64_t id;
    if (long_identity(h, volume, &id)) return true;
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(h, &info)) return false;
    *volume = info.dwVolumeSerialNumber;
    return true;
}

static bool leads_to_volume(HANDLE link) {
    uint8_t *data = malloc(MAXIMUM_REPARSE_DATA_BUFFER_SIZE);
    if (!data) return true;
    DWORD got = 0;
    bool leads = true;
    if (DeviceIoControl(link, FSCTL_GET_REPARSE_POINT, NULL, 0, data, MAXIMUM_REPARSE_DATA_BUFFER_SIZE, &got, NULL)) {
        static const WCHAR volume[] = L"\\??\\Volume{";
        const MountPointData *point = (const void *)data;
        size_t text_at = offsetof(MountPointData, text) + point->target_at;
        size_t need = sizeof volume - sizeof(WCHAR);
        leads = point->target_len >= need && text_at + need <= got && _wcsnicmp((const void *)(data + text_at), volume, need / sizeof(WCHAR)) == 0;
    }
    free(data);
    return leads;
}

bool cx_is_link(DWORD attributes, DWORD tag) { return attributes & FILE_ATTRIBUTE_REPARSE_POINT && IsReparseTagNameSurrogate(tag); }

static uint32_t kind_of(HANDLE h, uint32_t attributes, uint32_t tag) {
    bool is_dir = attributes & FILE_ATTRIBUTE_DIRECTORY;
    if (!cx_is_link(attributes, tag)) return is_dir ? CX_DIR : CX_FILE;
    if (is_dir && tag == IO_REPARSE_TAG_MOUNT_POINT && leads_to_volume(h)) return CX_MOUNT;
    return (attributes & MARKS_OF_FORMER_PLACE) == MARKS_OF_FORMER_PLACE ? CX_FORMER_PLACE : CX_LINK;
}

// A failed or partial size query must never turn a negative LARGE_INTEGER into exabytes.
void cleanx_win_measure(int64_t disk, int64_t apparent, CxStat *out) {
    if ((out->missing_sizes & CX_DISK_UNKNOWN) && disk >= 0) {
        out->disk = (uint64_t)disk;
        out->missing_sizes &= ~CX_DISK_UNKNOWN;
    }
    if ((out->missing_sizes & CX_APPARENT_UNKNOWN) && apparent >= 0) {
        out->apparent = (uint64_t)apparent;
        out->missing_sizes &= ~CX_APPARENT_UNKNOWN;
    }
}

static void start_measure(CxStat *out, int64_t disk, int64_t apparent) {
    out->disk = 0;
    out->apparent = 0;
    out->missing_sizes = CX_SIZES_UNKNOWN;
    cleanx_win_measure(disk, apparent, out);
}

static StatInfo unmeasured_stat(void) {
    StatInfo info = { 0 };
    info.allocated.QuadPart = -1;
    info.size.QuadPart = -1;
    return info;
}

static FILE_STANDARD_INFO unmeasured_standard(void) {
    FILE_STANDARD_INFO size = { 0 };
    size.AllocationSize.QuadPart = -1;
    size.EndOfFile.QuadPart = -1;
    return size;
}

static void take_stat(CxStat *out, HANDLE h, const StatInfo *in) {
    start_measure(out, in->allocated.QuadPart, in->size.QuadPart);
    out->ino = (uint64_t)in->id.QuadPart;
    out->links = in->links;
    out->kind = kind_of(h, in->attributes, in->tag);
}

static bool is_top_of_disk(HANDLE h) {
    WCHAR name[4];
    return GetFinalPathNameByHandleW(h, name, 4, FILE_NAME_OPENED | VOLUME_NAME_NONE) == 1 && name[0] == L'\\';
}

static int32_t read_stat(HANDLE h, CxStat *out) {
    StatInfo info = unmeasured_stat();
    IO_STATUS_BLOCK io = { 0 };
    memset(out, 0, sizeof *out);
    if (NtQueryInformationFile(h, &io, &info, sizeof info, NT_FILE_STAT) == 0 && io.Information >= sizeof info) {
        take_stat(out, h, &info);
        if (out->missing_sizes) {
            FILE_STANDARD_INFO size = unmeasured_standard();
            if (GetFileInformationByHandleEx(h, FileStandardInfo, &size, sizeof size))
                cleanx_win_measure(size.AllocationSize.QuadPart, size.EndOfFile.QuadPart, out);
        }
    } else {
        BY_HANDLE_FILE_INFORMATION known;
        FILE_STANDARD_INFO size = unmeasured_standard();
        FILE_ATTRIBUTE_TAG_INFO mark = { 0 };
        if (!GetFileInformationByHandle(h, &known)) return cx_errno(GetLastError());
        bool measured = GetFileInformationByHandleEx(h, FileStandardInfo, &size, sizeof size);
        (void)GetFileInformationByHandleEx(h, FileAttributeTagInfo, &mark, sizeof mark);
        if (measured) {
            start_measure(out, size.AllocationSize.QuadPart, size.EndOfFile.QuadPart);
        } else {
            // Identity and type remain usable even when the file system cannot report allocation.
            uint64_t length = (uint64_t)known.nFileSizeHigh << 32 | known.nFileSizeLow;
            start_measure(out, -1, !(known.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && length <= INT64_MAX ? (int64_t)length : -1);
        }
        out->ino = (uint64_t)known.nFileIndexHigh << 32 | known.nFileIndexLow;
        out->links = known.nNumberOfLinks;
        out->kind = kind_of(h, known.dwFileAttributes, mark.ReparseTag);
    }
    if (!volume_of(h, &out->dev)) return EIO;
    if (!is_usable_id(out->ino)) {
        uint64_t volume;
        if (!long_identity(h, &volume, &out->ino)) {
            if (!is_top_of_disk(h)) return ENOTSUP;
            out->ino = TOP_OF_DISK;
        }
    }
    return 0;
}

static int32_t refuse_kind(const CxStat *stat, bool wants_dir) {
    if (!wants_dir || stat->kind == CX_DIR) return 0;
    return stat->kind == CX_FILE ? ENOTDIR : ELOOP;
}

static int32_t open_named(const WCHAR *path, DWORD access, DWORD flags, HANDLE *entry, CxStat *stat) {
    *entry = CreateFileW(path, access | SYNCHRONIZE, CX_SHARE_ALL, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | flags, NULL);
    if (*entry == INVALID_HANDLE_VALUE) return cx_errno(GetLastError());
    int32_t error = read_stat(*entry, stat);
    if (error) CloseHandle(*entry);
    return error;
}

static int64_t real_path(HANDLE h, const WCHAR *asked, bool is_exact, uint8_t *real, size_t cap) {
    WCHAR *found = malloc(CX_WIDE_CAP * sizeof(WCHAR));
    if (!found) return -ENOMEM;
    bool is_known = final_path(h, found);
    if (is_known) name_by_drive(asked, found);
    int32_t error = !is_exact ? 0 : !is_known ? ENOTSUP : is_same_path(asked, found) ? 0 : ELOOP;
    int64_t n = error ? -error : cx_shown_path(is_known ? found : asked, real, cap);
    free(found);
    return n;
}

static int64_t open_path(const uint8_t *path, size_t len, DWORD access, bool is_exact, int32_t *entry, CxStat *stat, uint8_t *real, size_t cap) {
    int32_t error = 0;
    WCHAR *asked = is_exact ? cx_exact_path(path, len, &error) : asked_path(path, len, &error);
    if (!asked) return -error;
    HANDLE h;
    error = open_named(asked, access, is_exact ? FILE_FLAG_OPEN_REPARSE_POINT : 0, &h, stat);
    if (!error && is_exact && stat->kind == CX_MOUNT) {
        CloseHandle(h);
        error = open_named(asked, access, 0, &h, stat);
    }
    int64_t n = error ? -error : real_path(h, asked, is_exact, real, cap);
    free(asked);
    if (error) return n;
    if (n >= 0) error = refuse_kind(stat, access & FILE_LIST_DIRECTORY);
    if (error) n = -error;
    if (n < 0) CloseHandle(h);
    else *entry = raw_of(h);
    return n;
}

int64_t cleanx_win_open_folder(const uint8_t *path, size_t len, uint32_t follows, int32_t *folder, CxStat *stat, uint8_t *real, size_t cap) {
    return open_path(path, len, FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES, !follows, folder, stat, real, cap);
}

int64_t cleanx_win_locate(const uint8_t *path, size_t len, CxStat *stat, uint8_t *real, size_t cap) {
    int32_t place = 0;
    int64_t n = open_path(path, len, FILE_READ_ATTRIBUTES, false, &place, stat, real, cap);
    if (n >= 0) CloseHandle(cx_handle(place));
    return n;
}

static bool is_plain_name(const WCHAR *name, int64_t len) {
    if (len < 1 || len > 255 || wcscmp(name, L".") == 0 || wcscmp(name, L"..") == 0) return false;
    return wcspbrk(name, L"\\/:") == NULL;
}

int32_t cleanx_win_open(int32_t parent, const uint8_t *name, size_t len, uint32_t how, int32_t *entry, CxStat *stat) {
    WCHAR text[260];
    int64_t n = cx_wide(name, len, text, 260);
    if (n < 0) return (int32_t)-n;
    if (!is_plain_name(text, n)) return EINVAL;
    ACCESS_MASK access = FILE_READ_ATTRIBUTES;
    if (how & CX_TO_LIST) access |= FILE_LIST_DIRECTORY;
    if (how & CX_TO_REMOVE) access |= DELETE;
    HANDLE h = NULL;
    int32_t error = 0;
    for (DWORD wait = 1; wait <= 8; wait *= 2) {
        error = cx_open_below(cx_handle(parent), text, (USHORT)(n * sizeof(WCHAR)), access, &h);
        if (error != EBUSY || !(how & CX_TO_REMOVE)) break;
        Sleep(wait);
    }
    if (error) return error;
    error = read_stat(h, stat);
    if (!error) error = refuse_kind(stat, how & CX_TO_LIST);
    if (error) CloseHandle(h);
    else *entry = raw_of(h);
    return error;
}

void cleanx_win_close(int32_t entry) { CloseHandle(cx_handle(entry)); }

static bool may_remove_children(HANDLE folder) {
    HANDLE h;
    if (cx_open_below(folder, L"", 0, FILE_DELETE_CHILD, &h)) return false;
    CloseHandle(h);
    return true;
}

static bool may_remove(HANDLE folder, const FILE_ID_BOTH_DIR_INFO *found) {
    HANDLE h = NULL;
    int32_t error = cx_open_below(folder, found->FileName, (USHORT)found->FileNameLength, DELETE, &h);
    if (!error) CloseHandle(h);
    return error != EACCES;
}

static int32_t stat_by_name(HANDLE folder, const FILE_ID_BOTH_DIR_INFO *found, StatInfo *info) {
    if (!query_by_name) return ENOSYS;
    USHORT bytes = (USHORT)found->FileNameLength;
    UNICODE_STRING text = { bytes, bytes, (PWSTR)found->FileName };
    OBJECT_ATTRIBUTES object;
    InitializeObjectAttributes(&object, &text, OBJ_CASE_INSENSITIVE, folder, NULL);
    IO_STATUS_BLOCK io = { 0 };
    *info = unmeasured_stat();
    NTSTATUS status = query_by_name(&object, &io, info, sizeof *info, NT_FILE_STAT);
    if (status != 0) return NT_SUCCESS(status) ? EIO : errno_of(status);
    if (io.Information != 0 && io.Information < sizeof *info) return EIO;
    return 0;
}

static int32_t stat_by_handle(HANDLE folder, const FILE_ID_BOTH_DIR_INFO *found, CxStat *out) {
    HANDLE h = NULL;
    int32_t error = cx_open_below(folder, found->FileName, (USHORT)found->FileNameLength, FILE_READ_ATTRIBUTES, &h);
    if (error) return error;
    error = read_stat(h, out);
    CloseHandle(h);
    return error;
}

static int32_t describe(HANDLE folder, uint64_t volume, const FILE_ID_BOTH_DIR_INFO *found, CxStat *out, int *lets_go) {
    memset(out, 0, sizeof *out);
    out->dev = volume;
    bool is_special = found->FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT;
    StatInfo info;
    const bool by_name = !is_special && stat_by_name(folder, found, &info) == 0 && is_usable_id((uint64_t)info.id.QuadPart);
    if (by_name) {
        take_stat(out, NULL, &info);
        if (!out->missing_sizes) {
            *lets_go = info.access & DELETE ? 1 : 0;
            return 0;
        }
    }
    CxStat named = *out;
    int32_t error = stat_by_handle(folder, found, out);
    if (error == ENOENT) return error;
    if (error == 0) {
        // Only combine measurements of the same entry.
        if (by_name && out->dev == named.dev && out->ino == named.ino) {
            cleanx_win_measure(info.allocated.QuadPart, info.size.QuadPart, out);
            *lets_go = info.access & DELETE ? 1 : 0;
        }
    } else if (by_name) {
        *out = named;
        *lets_go = info.access & DELETE ? 1 : 0;
    } else {
        memset(out, 0, sizeof *out);
        out->dev = volume;
        out->ino = is_usable_id((uint64_t)found->FileId.QuadPart) ? (uint64_t)found->FileId.QuadPart : 0;
        out->links = 1;
        out->kind = cx_is_link(found->FileAttributes, found->EaSize) ? CX_LINK : found->FileAttributes & FILE_ATTRIBUTE_DIRECTORY ? CX_DIR : CX_FILE;
        start_measure(out, -1, -1);
    }
    if ((!by_name && error != 0) || (out->dev == volume && is_usable_id(out->ino) && out->ino == (uint64_t)found->FileId.QuadPart))
        cleanx_win_measure(found->AllocationSize.QuadPart, found->EndOfFile.QuadPart, out);
    return 0;
}

bool cx_is_dots(const FILE_ID_BOTH_DIR_INFO *found) {
    return found->FileName[0] == L'.' && (found->FileNameLength == 2 || (found->FileNameLength == 4 && found->FileName[1] == L'.'));
}

static int64_t list_batch(HANDLE folder, uint64_t volume, bool weighs_rights, const uint8_t *batch, uint8_t *out, size_t cap) {
    size_t used = 0;
    int parent_lets_go = -1;
    for (const uint8_t *at = batch;;) {
        const FILE_ID_BOTH_DIR_INFO *found = (const void *)at;
        CxRecord record = { 0 };
        int lets_go = -1;
        if (!cx_is_dots(found) && describe(folder, volume, found, &record.stat, &lets_go) == 0) {
            if (used + sizeof record + found->FileNameLength / 2 * 3 > cap) return -ENOMEM;
            if (weighs_rights && lets_go != 1) {
                if (parent_lets_go < 0) parent_lets_go = may_remove_children(folder);
                record.is_kept = !parent_lets_go && (lets_go == 0 || !may_remove(folder, found));
            }
            int64_t n = cx_narrow(found->FileName, found->FileNameLength / 2, out + used + sizeof record, cap - used - sizeof record);
            if (n < 0) return n;
            record.name_len = (uint32_t)n;
            memcpy(out + used, &record, sizeof record);
            used += sizeof record + (size_t)n;
        }
        if (found->NextEntryOffset == 0) return (int64_t)used;
        at += found->NextEntryOffset;
    }
}

int64_t cleanx_win_list(int32_t folder, uint64_t volume, uint32_t how, uint8_t *out, size_t cap) {
    InitOnceExecuteOnce(&found_once, find_calls, NULL, NULL);
    uint8_t *batch = malloc(CX_BATCH);
    if (!batch) return -ENOMEM;
    HANDLE h = cx_handle(folder);
    int64_t n = 0;
    bool is_first = how & CX_FROM_START;
    while (n == 0) {
        if (!GetFileInformationByHandleEx(h, is_first ? FileIdBothDirectoryRestartInfo : FileIdBothDirectoryInfo, batch, CX_BATCH)) {
            DWORD error = GetLastError();
            if (error != ERROR_NO_MORE_FILES && !(is_first && error == ERROR_FILE_NOT_FOUND)) n = -cx_errno(error);
            break;
        }
        is_first = false;
        n = list_batch(h, volume, how & CX_WEIGH_RIGHTS, batch, out, cap);
    }
    free(batch);
    return n;
}

int32_t cleanx_win_remove(int32_t entry) {
    HANDLE h = cx_handle(entry);
    FILE_DISPOSITION_INFO_EX full = { FILE_DISPOSITION_FLAG_DELETE | FILE_DISPOSITION_FLAG_POSIX_SEMANTICS | FILE_DISPOSITION_FLAG_IGNORE_READONLY_ATTRIBUTE };
    if (SetFileInformationByHandle(h, FileDispositionInfoEx, &full, sizeof full)) return 0;
    DWORD error = GetLastError();
    if (error != ERROR_INVALID_PARAMETER && error != ERROR_NOT_SUPPORTED && error != ERROR_INVALID_FUNCTION) return cx_errno(error);
    FILE_DISPOSITION_INFO plain = { TRUE };
    return SetFileInformationByHandle(h, FileDispositionInfo, &plain, sizeof plain) ? 0 : cx_errno(GetLastError());
}

int32_t cx_move_into(HANDLE entry, HANDLE folder, const WCHAR *name) {
    size_t bytes = wcslen(name) * sizeof(WCHAR);
    size_t size = offsetof(RenameInfo, name) + bytes + sizeof(WCHAR);
    RenameInfo *info = calloc(1, size);
    if (!info) return ENOMEM;
    info->root = folder;
    info->name_len = (ULONG)bytes;
    memcpy(info->name, name, bytes);
    IO_STATUS_BLOCK io;
    NTSTATUS status = NtSetInformationFile(entry, &io, info, (ULONG)size, NT_FILE_RENAME);
    free(info);
    return errno_of(status);
}

static int64_t real_mount(const WCHAR *name, uint8_t *out, size_t cap) {
    if (wcslen(name) <= 3) return cx_shown_path(name, out, cap);
    WCHAR *asked = malloc(CX_WIDE_CAP * sizeof(WCHAR));
    if (!asked) return -ENOMEM;
    int64_t n = _snwprintf_s(asked, CX_WIDE_CAP, _TRUNCATE, L"\\\\?\\%ls", name) < 0 ? -ENAMETOOLONG : 0;
    if (n == 0) {
        asked[bare_len(asked)] = 0;
        HANDLE h = CreateFileW(asked, FILE_READ_ATTRIBUTES, CX_SHARE_ALL, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        n = h == INVALID_HANDLE_VALUE ? cx_shown_path(asked, out, cap) : real_path(h, asked, false, out, cap);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    free(asked);
    return n;
}

static int64_t list_mounts(uint8_t *out, size_t cap) {
    WCHAR volume[64];
    HANDLE search = FindFirstVolumeW(volume, 64);
    if (search == INVALID_HANDLE_VALUE) return -cx_errno(GetLastError());
    WCHAR *names = malloc(CX_WIDE_CAP * sizeof(WCHAR));
    size_t used = 0;
    int64_t error = names ? 0 : -ENOMEM;
    while (!error) {
        DWORD got = 0;
        if (GetVolumePathNamesForVolumeNameW(volume, names, CX_WIDE_CAP, &got)) {
            for (const WCHAR *name = names; *name && !error; name += wcslen(name) + 1) {
                int64_t n = real_mount(name, out + used, cap - used);
                if (n < 0 || used + (size_t)n >= cap) { error = -ENAMETOOLONG; break; }
                used += (size_t)n;
                out[used++] = 0;
            }
        } else {
            error = -cx_errno(GetLastError());
        }
        if (!error && !FindNextVolumeW(search, volume, 64)) {
            if (GetLastError() != ERROR_NO_MORE_FILES) error = -cx_errno(GetLastError());
            break;
        }
    }
    free(names);
    FindVolumeClose(search);
    return error ? error : (int64_t)used;
}

int64_t cleanx_win_mounts(uint8_t *out, size_t cap) {
    int64_t n = list_mounts(out, cap);
    for (int i = 1; n < 0 && i < MOST_LISTINGS; i++) n = list_mounts(out, cap);
    return n;
}
