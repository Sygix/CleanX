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

#define SHARE_ALL    (FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE)
#define WIDE_CAP     32768u
#define MOST_TRIES   64
#define LONGEST_TYPE 32u
#define DEEPEST      256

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

static int32_t usual_bin(const WCHAR *item, WCHAR *bin, DWORD cap) {
    if (!GetVolumePathNameW(item, bin, cap - 256)) return cx_errno(GetLastError());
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
    HANDLE h = CreateFileW(path, access, SHARE_ALL, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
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

static int64_t size_below(HANDLE folder, int depth) {
    uint8_t *batch = depth < DEEPEST ? malloc(WIDE_CAP) : NULL;
    int64_t total = 0;
    if (!batch) return 0;
    FILE_INFO_BY_HANDLE_CLASS how = FileIdBothDirectoryRestartInfo;
    while (GetFileInformationByHandleEx(folder, how, batch, WIDE_CAP)) {
        how = FileIdBothDirectoryInfo;
        for (const uint8_t *at = batch;;) {
            const FILE_ID_BOTH_DIR_INFO *found = (const void *)at;
            uint8_t name[800];
            int64_t len = cx_narrow(found->FileName, found->FileNameLength / 2, name, sizeof name);
            CxStat stat;
            int32_t below = 0;
            if (!(found->FileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                total += found->EndOfFile.QuadPart;
            } else if (len > 0 && cleanx_win_open((int32_t)(intptr_t)folder, name, (size_t)len, CX_TO_LIST, &below, &stat) == 0) {
                total += size_below(cx_handle(below), depth + 1);
                CloseHandle(cx_handle(below));
            }
            if (found->NextEntryOffset == 0) break;
            at += found->NextEntryOffset;
        }
    }
    free(batch);
    return total;
}

static int64_t size_of(HANDLE item) {
    FILE_STANDARD_INFO info;
    if (!GetFileInformationByHandleEx(item, FileStandardInfo, &info, sizeof info)) return 0;
    if (!info.Directory) return info.EndOfFile.QuadPart;
    HANDLE folder = ReOpenFile(item, FILE_LIST_DIRECTORY | SYNCHRONIZE, SHARE_ALL, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT);
    if (folder == INVALID_HANDLE_VALUE) return 0;
    int64_t total = size_below(folder, 0);
    CloseHandle(folder);
    return total;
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
    int64_t size = size_of(item);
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
    int32_t error = 0;
    HANDLE item = cx_handle(entry), bin = NULL;
    WCHAR *from = cx_exact_path(path, len, &error);
    WCHAR *bin_path = error ? NULL : only_len ? cx_exact_path(only, only_len, &error) : malloc(WIDE_CAP * sizeof(WCHAR));
    WCHAR *kept = malloc(WIDE_CAP * sizeof(WCHAR));
    int64_t n = 0;
    if (!error && (!from || !bin_path || !kept)) error = ENOMEM;
    if (!error && only_len == 0) error = usual_bin(from, bin_path, WIDE_CAP);
    if (!error && only_len) make_folders(bin_path);
    if (!error) bin = open_bin(bin_path, &error);
    if (!error) {
        bool on_share = wcsncmp(from, L"\\\\?\\UNC\\", 8) == 0;
        error = on_share ? ENOTSUP : stow(item, bin, bin_path, from + 4, kept, WIDE_CAP);
    }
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
