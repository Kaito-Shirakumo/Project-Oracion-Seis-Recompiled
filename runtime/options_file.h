/* Replace one UTF-8 setting atomically; preserve every unrelated line verbatim. */
#pragma once
#include <errno.h>
#ifdef _WIN32
#include <windows.h>
typedef wchar_t OptPath;
#define OPT_OPEN _wfopen
#define OPT_R L"rb"
#define OPT_W L"wb"
#else
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
typedef char OptPath;
#define OPT_OPEN fopen
#define OPT_R "rb"
#define OPT_W "wb"
#endif

static int option_write(const OptPath *path, const char *key, const char *value, int initial) {
    if (!path || !*path) return 0;
    int ok = 0;
#ifdef _WIN32
    HANDLE lock = CreateMutexW(NULL, FALSE, L"Local\\OracionSeisOptions");
    if (!lock) return 0;
    DWORD result = WaitForSingleObject(lock, INFINITE);
    if (result != WAIT_OBJECT_0 && result != WAIT_ABANDONED) { CloseHandle(lock); return 0; }
    size_t count = wcslen(path) + 10;
    wchar_t *tmp = calloc(count, sizeof *tmp);
    if (tmp) swprintf(tmp, count, L"%ls.new", path);
#else
    size_t count = strlen(path) + 10;
    char *tmp = malloc(count), *lockpath = malloc(count);
    if (!tmp || !lockpath) { free(tmp); free(lockpath); return 0; }
    snprintf(tmp, count, "%s.new", path);
    snprintf(lockpath, count, "%s.lock", path);
    int lock = open(lockpath, O_CREAT | O_RDWR, 0600);
    free(lockpath);
    if (lock < 0 || flock(lock, LOCK_EX)) { if (lock >= 0) close(lock); free(tmp); return 0; }
#endif
    char *data = NULL;
    FILE *src = NULL, *out = NULL;
    if (!tmp) goto done;
    src = OPT_OPEN(path, OPT_R);
    long size = 0;
    if (src) {
        if (fseek(src, 0, SEEK_END) || (size = ftell(src)) < 0 || fseek(src, 0, SEEK_SET)) goto done;
        data = malloc((size_t)size + 1);
        if (!data || fread(data, 1, size, src) != (size_t)size) goto done;
        data[size] = 0;
        fclose(src);
        src = NULL;
    } else if (errno != ENOENT) goto done;
    out = OPT_OPEN(tmp, OPT_W);
    if (!out) goto done;
    size_t pos = 0, length = strlen(key);
    if (size >= 3 && !memcmp(data, "\xef\xbb\xbf", 3)) {
        if (fwrite(data, 1, 3, out) != 3) goto done;
        pos = 3;
    }
    int matched = 0, newline = 1;
    while (pos < (size_t)size) {
        char *end = memchr(data + pos, '\n', size-pos);
        size_t len = end ? (size_t)(end-data-pos)+1 : size-pos;
        if (len > length && !memcmp(data+pos,key,length) && data[pos+length]=='=') {
            if (initial && strtoul(data+pos+length+1, NULL, 10)) goto done;
            if (!matched && fprintf(out, "%s=%s\n", key, value) < 0) goto done;
            matched = newline = 1;
        } else {
            if (fwrite(data+pos,1,len,out) != len) goto done;
            newline = end != NULL;
        }
        pos += len;
    }
    if (!matched && fprintf(out, "%s%s=%s\n", newline ? "" : "\n",key,value) < 0) goto done;
    int closed = fclose(out);
    out = NULL;
    if (closed) goto done;
#ifdef _WIN32
    ok = MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    ok = rename(tmp,path) == 0;
#endif
done:
    if (out) fclose(out);
    if (src) fclose(src);
#ifdef _WIN32
    if (!ok && tmp) DeleteFileW(tmp);
    ReleaseMutex(lock); CloseHandle(lock);
#else
    if (!ok) unlink(tmp);
    close(lock);
#endif
    free(tmp); free(data);
    return ok;
}

static int option_set(const OptPath *path, const char *key, const char *value) {
    return option_write(path, key, value, 0);
}
