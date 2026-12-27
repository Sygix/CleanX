#include <windows.h>
#include <bcrypt.h>
#include <errno.h>
#include <sddl.h>
#include <shlobj.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "files.h"

#define MOST_TRIES   64
#define LONGEST_TYPE 32u
#define DEEPEST      256
#define NOT_LOCAL    (FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS | FILE_ATTRIBUTE_OFFLINE)

typedef struct {
    int64_t  version, size;
    FILETIME moved;
    uint32_t path_len;
} Notice;

static WCHAR *own_sid(void) {
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return NULL;
    union { TOKEN_USER user; uint8_t room[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]; } who;
    DWORD got = 0;
    WCHAR *text = NULL;
    if (GetTokenInformation(token, TokenUser, &who, sizeof who, &got)) (void)ConvertSidToStringSidW(who.user.User.Sid, &text);
    CloseHandle(token);
    return text;
}

static bool is_there(const WCHAR *path) { return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES; }

static void mark_as_bin(const WCHAR *bin) {
    static const char words[] = "[.ShellClassInfo]\r\nCLSID={645FF040-5081-101B-9F08-00AA002F954E}\r\nLocalizedResourceName=@%SystemRoot%\\system32\\shell32.dll,-8964\r\n";
    WCHAR path[MAX_PATH];
    if (_snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%ls\\desktop.ini", bin) < 0) return;
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD done;
    (void)WriteFile(h, words, sizeof words - 1, &done, NULL);
    CloseHandle(h);
}

static int32_t make_own_bin(const WCHAR *bin, const WCHAR *sid) {
    WCHAR rights[400];
    if (_snwprintf_s(rights, 400, _TRUNCATE, L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;FA;;;%ls)", sid) < 0) return EINVAL;
    SECURITY_ATTRIBUTES security = { sizeof security, NULL, FALSE };
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(rights, SDDL_REVISION_1, &security.lpSecurityDescriptor, NULL)) return cx_errno(GetLastError());
    int32_t error = CreateDirectoryW(bin, &security) ? 0 : cx_errno(GetLastError());
    LocalFree(security.lpSecurityDescriptor);
    if (error) return error == EEXIST ? 0 : error;
    (void)SetFileAttributesW(bin, FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
    mark_as_bin(bin);
    return 0;
}

static bool has_bins_by_user(const WCHAR *disk) {
    DWORD traits;
    return GetDriveTypeW(disk) == DRIVE_FIXED && GetVolumeInformationW(disk, NULL, 0, NULL, NULL, &traits, NULL, 0) && traits & FILE_PERSISTENT_ACLS;
}

static int32_t usual_bin(const WCHAR *item, WCHAR *bin, DWORD cap) {
    if (!GetVolumePathNameW(item, bin, cap - 256)) return cx_errno(GetLastError());
    if (!has_bins_by_user(bin)) return ENOTSUP;
    wcscat_s(bin, cap, L"$Recycle.Bin");
    if (!is_there(bin)) return ENOTSUP;
    WCHAR *sid = own_sid();
    if (!sid) return ENOTSUP;
    wcscat_s(bin, cap, L"\\");
    wcscat_s(bin, cap, sid);
    int32_t error = is_there(bin) ? 0 : make_own_bin(bin, sid);
    LocalFree(sid);
    return error ? ENOTSUP : 0;
}

static void make_folders(WCHAR *path) {
    for (WCHAR *at = path + 7; *at; at++) {
        if (*at != L'\\') continue;
        *at = 0;
        (void)CreateDirectoryW(path, NULL);
        *at = L'\\';
    }
    (void)CreateDirectoryW(path, NULL);
}

static HANDLE open_bin(const WCHAR *path, int32_t *error) {
    DWORD access = FILE_LIST_DIRECTORY | FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY | FILE_READ_ATTRIBUTES | SYNCHRONIZE;
    HANDLE h = CreateFileW(path, access, CX_SHARE_ALL, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    BY_HANDLE_FILE_INFORMATION info;
    if (h == INVALID_HANDLE_VALUE) {
        *error = cx_errno(GetLastError());
        return NULL;
    }
    bool is_folder = GetFileInformationByHandle(h, &info) && info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
    if (is_folder) return h;
    CloseHandle(h);
    *error = ENOTSUP;
    return NULL;
}

static int32_t weigh_folder(HANDLE folder, int depth, int64_t *size);

static int32_t weigh_found(HANDLE folder, const FILE_ID_BOTH_DIR_INFO *found, int depth, int64_t *size) {
    if (cx_is_dots(found)) return 0;
    if (found->FileAttributes & (NOT_LOCAL | FILE_ATTRIBUTE_RECALL_ON_OPEN)) return ENOTSUP;
    if (!(found->FileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        *size += found->EndOfFile.QuadPart;
        return 0;
    }
    if (found->FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT && IsReparseTagNameSurrogate(found->EaSize)) return 0;
    HANDLE below;
    int32_t error = cx_open_below(folder, found->FileName, (USHORT)found->FileNameLength, FILE_LIST_DIRECTORY, &below);
    if (error) return error == ENOENT ? 0 : error;
    error = weigh_folder(below, depth + 1, size);
    CloseHandle(below);
    return error;
}

static int32_t weigh_folder(HANDLE folder, int depth, int64_t *size) {
    if (depth == DEEPEST) return ENOTSUP;
    uint8_t *batch = malloc(CX_BATCH);
    if (!batch) return ENOMEM;
    FILE_INFO_BY_HANDLE_CLASS how = FileIdBothDirectoryRestartInfo;
    int32_t error = 0;
    while (!error) {
        if (!GetFileInformationByHandleEx(folder, how, batch, CX_BATCH)) {
            DWORD end = GetLastError();
            if (end != ERROR_NO_MORE_FILES && end != ERROR_FILE_NOT_FOUND) error = cx_errno(end);
            break;
        }
        how = FileIdBothDirectoryInfo;
        for (const uint8_t *at = batch; !error;) {
            const FILE_ID_BOTH_DIR_INFO *found = (const void *)at;
            error = weigh_found(folder, found, depth, size);
            if (found->NextEntryOffset == 0) break;
            at += found->NextEntryOffset;
        }
    }
    free(batch);
    return error;
}

static int32_t weigh(HANDLE item, int64_t *size) {
    FILE_STANDARD_INFO info;
    FILE_ATTRIBUTE_TAG_INFO mark;
    if (!GetFileInformationByHandleEx(item, FileStandardInfo, &info, sizeof info)) return cx_errno(GetLastError());
    if (!GetFileInformationByHandleEx(item, FileAttributeTagInfo, &mark, sizeof mark)) return cx_errno(GetLastError());
    if (mark.FileAttributes & NOT_LOCAL) return ENOTSUP;
    *size = info.Directory ? 0 : info.EndOfFile.QuadPart;
    if (!info.Directory || IsReparseTagNameSurrogate(mark.ReparseTag)) return 0;
    HANDLE folder;
    int32_t error = cx_open_below(item, L"", 0, FILE_LIST_DIRECTORY, &folder);
    if (error) return error;
    error = weigh_folder(folder, 0, size);
    CloseHandle(folder);
    return error;
}

static int32_t write_notice(const WCHAR *path, const WCHAR *item, int64_t size) {
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return cx_errno(GetLastError());
    Notice notice = { .version = 2, .size = size, .path_len = (uint32_t)wcslen(item) + 1 };
    GetSystemTimeAsFileTime(&notice.moved);
    DWORD head = 0, body = 0, length = notice.path_len * (DWORD)sizeof(WCHAR);
    const DWORD fixed = offsetof(Notice, path_len) + sizeof notice.path_len;
    bool ok = WriteFile(h, &notice, fixed, &head, NULL) && WriteFile(h, item, length, &body, NULL);
    int32_t error = ok ? 0 : cx_errno(GetLastError());
    if (ok && (head != fixed || body != length)) error = ENOSPC;
    CloseHandle(h);
    if (error) DeleteFileW(path);
    return error;
}

static bool draw_letters(WCHAR *out, size_t len) {
    static const WCHAR letters[] = L"0123456789ABCDEFGHIJKLMNOPQRSTUV";
    uint8_t drawn[8];
    if (len > sizeof drawn || BCryptGenRandom(NULL, drawn, sizeof drawn, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return false;
    for (size_t i = 0; i < len; i++) out[i] = letters[drawn[i] & 31];
    out[len] = 0;
    return true;
}

static const WCHAR *type_of(const WCHAR *item) {
    const WCHAR *leaf = wcsrchr(item, L'\\');
    const WCHAR *dot = leaf ? wcsrchr(leaf, L'.') : NULL;
    return dot && wcslen(dot) <= LONGEST_TYPE && !wcschr(dot, L' ') ? dot : L"";
}

static int32_t stow(HANDLE item, HANDLE bin, const WCHAR *bin_path, const WCHAR *shown, WCHAR *kept, size_t cap) {
    int64_t size = 0;
    int32_t refusal = weigh(item, &size);
    if (refusal) return refusal;
    WCHAR drawn[8], name[64];
    for (int i = 0; i < MOST_TRIES; i++) {
        if (!draw_letters(drawn, 6)) return EIO;
        if (_snwprintf_s(kept, cap, _TRUNCATE, L"%ls\\$I%ls%ls", bin_path, drawn, type_of(shown)) < 0) return ENAMETOOLONG;
        if (_snwprintf_s(name, 64, _TRUNCATE, L"$R%ls%ls", drawn, type_of(shown)) < 0) return ENAMETOOLONG;
        int32_t error = write_notice(kept, shown, size);
        if (error == EEXIST) continue;
        if (error) return error == EACCES ? ENOTSUP : error;
        error = cx_move_into(item, bin, name);
        if (error) DeleteFileW(kept);
        if (error == EEXIST) continue;
        if (!error) kept[wcslen(bin_path) + 2] = L'R';
        return error == EACCES ? EBUSY : error;
    }
    return EEXIST;
}

int64_t cleanx_win_recycle(int32_t entry, const uint8_t *path, size_t len, const uint8_t *only, size_t only_len, uint8_t *out, size_t cap) {
    HANDLE item = cx_handle(entry), bin = NULL;
    if (!cx_is_local(item)) return -ENOTSUP;
    int32_t error = 0;
    WCHAR *from = cx_exact_path(path, len, &error);
    WCHAR *bin_path = error ? NULL : only_len ? cx_exact_path(only, only_len, &error) : malloc(CX_WIDE_CAP * sizeof(WCHAR));
    WCHAR *kept = malloc(CX_WIDE_CAP * sizeof(WCHAR));
    int64_t n = 0;
    if (!error && (!from || !bin_path || !kept)) error = ENOMEM;
    if (!error && only_len == 0) error = usual_bin(from, bin_path, CX_WIDE_CAP);
    if (!error && only_len) make_folders(bin_path);
    if (!error) bin = open_bin(bin_path, &error);
    if (!error) error = stow(item, bin, bin_path, from + 4, kept, CX_WIDE_CAP);
    if (!error) {
        n = cx_shown_path(kept, out, cap);
        if (only_len == 0) {
            FILE_STANDARD_INFO info = { 0 };
            (void)GetFileInformationByHandleEx(item, FileStandardInfo, &info, sizeof info);
            SHChangeNotify(info.Directory ? SHCNE_RMDIR : SHCNE_DELETE, SHCNF_PATHW | SHCNF_FLUSHNOWAIT, from + 4, NULL);
            SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW | SHCNF_FLUSHNOWAIT, bin_path, NULL);
        }
    }
    if (bin) CloseHandle(bin);
    free(from); free(bin_path); free(kept);
    return error ? -error : n;
}
