#include "web_files.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/syscall.h>
#endif

bool web_protected_entry(const web_share *share, const struct stat *info) {
    for (size_t i = 0; i < sizeof share->protected_dirs / sizeof share->protected_dirs[0]; ++i) {
        const struct stat *dir = &share->protected_dirs[i];
        if (S_ISDIR(dir->st_mode) && info->st_dev == dir->st_dev && info->st_ino == dir->st_ino)
            return true;
    }
    return false;
}

bool web_visible_name(const web_share *share, const char *name, bool at_root) {
    if (!*name || *name == '.' || strchr(name, '/') || strchr(name, '\\') ||
        (at_root && share->internal_storage && !strcasecmp(name, "system")))
        return false;
    for (const unsigned char *c = (const unsigned char *)name; *c; ++c)
        if (*c < 32 || *c == 127) return false;
    return true;
}

/* Open one component at a time so symlinks cannot escape the shared root. */
int web_open_shared(const web_share *share, const char *path, bool download) {
    int fd = openat(share->root, ".", O_RDONLY | O_DIRECTORY);
    char components[EC_PATH];
    strcpy(components, path);
    char *part = components;
    bool at_root = true;
    while (fd >= 0 && *path) {
        char *next = strchr(part, '/');
        if (next) *next++ = 0;
        struct stat info;
        int child = -1;
        if (!web_visible_name(share, part, at_root)) {
            errno = EACCES;
        } else {
            bool directory = !download || next;
            int flags = O_RDONLY | O_NOFOLLOW | O_NONBLOCK;
            if (directory) flags |= O_DIRECTORY;
            if (directory || (!fstatat(fd, part, &info, AT_SYMLINK_NOFOLLOW) && S_ISREG(info.st_mode)))
                child = openat(fd, part, flags);
            if (child >= 0 &&
                (fstat(child, &info) || web_protected_entry(share, &info) ||
                 (directory ? !S_ISDIR(info.st_mode) : !S_ISREG(info.st_mode)))) {
                close(child);
                child = -1;
                errno = EACCES;
            }
        }
        close(fd);
        fd = child;
        if (!next) break;
        part = next;
        at_root = false;
    }
    return fd;
}

int web_open_parent(const web_share *share, char *path, const char **name) {
    char *slash = strrchr(path, '/');
    *name = slash ? slash + 1 : path;
    if (!web_visible_name(share, *name, !slash)) {
        errno = EACCES;
        return -1;
    }
    if (!slash) return web_open_shared(share, "", false);
    *slash = 0;
    int fd = web_open_shared(share, path, false);
    *slash = '/';
    struct stat root, folder;
    if (fd >= 0 && (fstat(share->root, &root) || fstat(fd, &folder) || folder.st_dev != root.st_dev)) {
        close(fd);
        errno = EACCES;
        return -1;
    }
    return fd;
}

static int checked_entry(const web_share *share, int parent, const char *name, struct stat *info) {
    struct stat folder;
    if (fstat(parent, &folder) || fstatat(parent, name, info, AT_SYMLINK_NOFOLLOW)) return -1;
    if (info->st_dev != folder.st_dev || web_protected_entry(share, info)) {
        errno = EACCES;
        return -1;
    }
    return 0;
}

static int walk_entry(const web_share *share, int parent, const char *name, char *path, size_t capacity,
                      unsigned depth, bool archive, web_tree_visitor visit, void *context) {
    struct stat info;
    if (depth == WEB_TREE_DEPTH) {
        errno = ELOOP;
        return -1;
    }
    if (archive && depth && !web_visible_name(share, name, false)) return 0;
    if (checked_entry(share, parent, name, &info)) {
        if (archive && depth && errno == EACCES) return 0;
        return -1;
    }
    if (archive && !S_ISREG(info.st_mode) && !S_ISDIR(info.st_mode)) return 0;
    if (visit && visit(context, parent, name, path, &info, false)) return -1;
    if (S_ISDIR(info.st_mode)) {
        int fd = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
        if (fd < 0) return -1;
        struct stat opened;
        if (fstat(fd, &opened) || opened.st_ino != info.st_ino || opened.st_dev != info.st_dev) {
            close(fd);
            errno = EAGAIN;
            return -1;
        }
        DIR *dir = fdopendir(fd);
        if (!dir) {
            int error = errno;
            close(fd);
            errno = error;
            return -1;
        }
        int error = 0;
        size_t length = strlen(path);
        while (true) {
            errno = 0;
            struct dirent *entry = readdir(dir);
            if (!entry) {
                error = errno;
                break;
            }
            if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, "..")) continue;
            size_t child_length = strlen(entry->d_name);
            if (length + child_length + 2 > capacity) {
                error = ENAMETOOLONG;
                break;
            }
            path[length] = '/';
            memcpy(path + length + 1, entry->d_name, child_length + 1);
            if (walk_entry(share, fd, entry->d_name, path, capacity, depth + 1, archive, visit, context)) {
                error = errno;
                break;
            }
        }
        path[length] = 0;
        closedir(dir);
        if (error) {
            errno = error;
            return -1;
        }
    }
    return visit ? visit(context, parent, name, path, &info, true) : 0;
}

int web_tree(const web_share *share, int parent, const char *name, char *path, size_t capacity,
             bool archive, web_tree_visitor visit, void *context) {
    return walk_entry(share, parent, name, path, capacity, 0, archive, visit, context);
}

static int remove_entry(void *context, int parent, const char *name, const char *path,
                        const struct stat *info, bool leaving) {
    (void)context;
    (void)path;
    return leaving ? unlinkat(parent, name, S_ISDIR(info->st_mode) ? AT_REMOVEDIR : 0) : 0;
}

int web_remove(const web_share *share, int parent, const char *name) {
    struct stat info;
    if (checked_entry(share, parent, name, &info)) return -1;
    if (!S_ISREG(info.st_mode) && !S_ISDIR(info.st_mode)) {
        errno = EACCES;
        return -1;
    }
    char path[EC_PATH];
    strcpy(path, name);
    if (web_tree(share, parent, name, path, sizeof path, false, NULL, NULL)) return -1;
    return web_tree(share, parent, name, path, sizeof path, false, remove_entry, NULL);
}

int web_move_new(int parent, const char *source, const char *destination) {
#if defined(__linux__) && defined(SYS_renameat2)
    /* RENAME_NOREPLACE when supported, including on modern Linux FAT mounts. */
    if (!syscall(SYS_renameat2, parent, source, parent, destination, 1)) return 0;
    if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP) return -1;
#elif defined(__APPLE__)
    if (!renameatx_np(parent, source, parent, destination, RENAME_EXCL)) return 0;
    if (errno != ENOTSUP && errno != EINVAL) return -1;
#endif
    /* The caller holds the WEB write lock on older filesystems and kernels. */
    struct stat target;
    if (!fstatat(parent, destination, &target, AT_SYMLINK_NOFOLLOW)) {
        errno = EEXIST;
        return -1;
    }
    if (errno != ENOENT) return -1;
    return renameat(parent, source, parent, destination);
}

int web_rename(const web_share *share, int parent, const char *old_name, const char *new_name) {
    struct stat info;
    if (checked_entry(share, parent, old_name, &info)) return -1;
    if (!S_ISREG(info.st_mode) && !S_ISDIR(info.st_mode)) {
        errno = EACCES;
        return -1;
    }
    if (!strcmp(old_name, new_name)) return 0;
    if (S_ISDIR(info.st_mode)) {
        char path[EC_PATH];
        strcpy(path, old_name);
        if (web_tree(share, parent, old_name, path, sizeof path, false, NULL, NULL)) return -1;
    }
    struct stat target;
    if (!strcasecmp(old_name, new_name) && !fstatat(parent, new_name, &target, AT_SYMLINK_NOFOLLOW) &&
        info.st_ino == target.st_ino && info.st_dev == target.st_dev)
        return renameat(parent, old_name, parent, new_name);
    return web_move_new(parent, old_name, new_name);
}
