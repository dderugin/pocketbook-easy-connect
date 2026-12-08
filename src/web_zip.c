/* Stream a ZIP32 archive with stored entries and a spooled central directory. */
#include "web_files.h"
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <zlib.h>

enum { ZIP_LOCAL = 30, ZIP_DESCRIPTOR = 16, ZIP_CENTRAL = 46, ZIP_END = 22 };

typedef struct {
    uint64_t bytes;
    unsigned count;
} zip_plan;

typedef struct {
    FILE *out, *index;
    uint64_t position;
    uint64_t index_size;
    unsigned count;
} zip_writer;

static void put16(unsigned char *out, unsigned value) {
    out[0] = (unsigned char)value;
    out[1] = (unsigned char)(value >> 8);
}

static void put32(unsigned char *out, uint32_t value) {
    put16(out, value);
    put16(out + 2, value >> 16);
}

static int plan_entry(void *context, int parent, const char *name, const char *path,
                      const struct stat *info, bool leaving) {
    (void)parent;
    (void)name;
    if (leaving) return 0;
    zip_plan *plan = context;
    bool folder = S_ISDIR(info->st_mode);
    size_t length = strlen(path) + folder;
    if (!folder && (info->st_size < 0 || (uint64_t)info->st_size >= UINT32_MAX)) {
        errno = EFBIG;
        return -1;
    }
    plan->bytes += ZIP_LOCAL + ZIP_CENTRAL + 2 * length;
    if (!folder) plan->bytes += ZIP_DESCRIPTOR + (uint64_t)info->st_size;
    if (++plan->count >= UINT16_MAX || plan->bytes >= UINT32_MAX) {
        errno = EFBIG;
        return -1;
    }
    return 0;
}

int web_prepare_archive(const web_share *share, int parent, const char *name) {
    struct stat info;
    if (fstatat(parent, name, &info, AT_SYMLINK_NOFOLLOW)) return -1;
    if (!S_ISDIR(info.st_mode)) {
        errno = ENOTDIR;
        return -1;
    }
    zip_plan plan = {.bytes = ZIP_END};
    char path[EC_PATH];
    strcpy(path, name);
    return web_tree(share, parent, name, path, sizeof path, true, plan_entry, &plan);
}

static int write_bytes(FILE *out, const void *data, size_t size) {
    if (fwrite(data, 1, size, out) == size) return 0;
    errno = EIO;
    return -1;
}

static int write_name(FILE *out, const char *path, bool folder) {
    if (write_bytes(out, path, strlen(path))) return -1;
    return folder ? write_bytes(out, "/", 1) : 0;
}

static int stream_entry(void *context, int parent, const char *name, const char *path,
                        const struct stat *info, bool leaving) {
    if (leaving) return 0;
    zip_writer *zip = context;
    bool folder = S_ISDIR(info->st_mode);
    size_t length = strlen(path) + folder;
    uint64_t size = folder ? 0 : (uint64_t)info->st_size;
    uint64_t next = zip->position + ZIP_LOCAL + length + size + (folder ? 0 : ZIP_DESCRIPTOR);
    if (next + zip->index_size + ZIP_CENTRAL + length + ZIP_END >= UINT32_MAX ||
        zip->count + 1 >= UINT16_MAX) {
        errno = EFBIG;
        return -1;
    }
    unsigned char local[ZIP_LOCAL] = {0}, central[ZIP_CENTRAL] = {0};
    unsigned flags = 0x800 | (folder ? 0 : 8);
    put32(local, 0x04034b50);
    put16(local + 4, 20);
    put16(local + 6, flags);
    put16(local + 12, 0x21);
    put16(local + 26, (unsigned)length);
    if (write_bytes(zip->out, local, sizeof local) || write_name(zip->out, path, folder)) return -1;

    uint32_t crc = 0;
    if (!folder) {
        int fd = openat(parent, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
        if (fd < 0) return -1;
        struct stat opened;
        if (fstat(fd, &opened) || !S_ISREG(opened.st_mode) || opened.st_ino != info->st_ino ||
            opened.st_dev != info->st_dev || opened.st_size != info->st_size) {
            close(fd);
            errno = EAGAIN;
            return -1;
        }
        unsigned char buffer[16384];
        for (uint64_t remaining = size; remaining;) {
            size_t chunk = remaining < sizeof buffer ? (size_t)remaining : sizeof buffer;
            ssize_t count = read(fd, buffer, chunk);
            if (count < 0 && errno == EINTR) continue;
            if (count <= 0 || write_bytes(zip->out, buffer, (size_t)count)) {
                close(fd);
                errno = EIO;
                return -1;
            }
            crc = (uint32_t)crc32(crc, buffer, (unsigned)count);
            remaining -= (uint64_t)count;
        }
        close(fd);
        unsigned char descriptor[ZIP_DESCRIPTOR];
        put32(descriptor, 0x08074b50);
        put32(descriptor + 4, crc);
        put32(descriptor + 8, (uint32_t)size);
        put32(descriptor + 12, (uint32_t)size);
        if (write_bytes(zip->out, descriptor, sizeof descriptor)) return -1;
    }

    put32(central, 0x02014b50);
    put16(central + 4, 20);
    put16(central + 6, 20);
    put16(central + 8, flags);
    put16(central + 14, 0x21);
    put32(central + 16, crc);
    put32(central + 20, (uint32_t)size);
    put32(central + 24, (uint32_t)size);
    put16(central + 28, (unsigned)length);
    put32(central + 38, folder ? 0x10 : 0);
    put32(central + 42, (uint32_t)zip->position);
    if (write_bytes(zip->index, central, sizeof central) || write_name(zip->index, path, folder))
        return -1;
    zip->position = next;
    zip->index_size += ZIP_CENTRAL + length;
    ++zip->count;
    return 0;
}

int web_write_archive(FILE *out, FILE *index, const web_share *share, int parent, const char *name) {
    zip_writer zip = {.out = out, .index = index};
    char path[EC_PATH];
    strcpy(path, name);
    if (web_tree(share, parent, name, path, sizeof path, true, stream_entry, &zip) ||
        fseek(index, 0, SEEK_SET))
        return -1;
    char buffer[16384];
    for (size_t count; (count = fread(buffer, 1, sizeof buffer, index));)
        if (write_bytes(out, buffer, count)) return -1;
    if (ferror(index)) return -1;
    unsigned char end[ZIP_END] = {0};
    put32(end, 0x06054b50);
    put16(end + 8, zip.count);
    put16(end + 10, zip.count);
    put32(end + 12, (uint32_t)zip.index_size);
    put32(end + 16, (uint32_t)zip.position);
    return write_bytes(out, end, sizeof end);
}
