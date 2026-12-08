#ifndef EASY_CONNECT_WEB_FILES_H
#define EASY_CONNECT_WEB_FILES_H

#include "ec.h"
#include <sys/stat.h>

enum { WEB_TOKEN_SIZE = 33, WEB_TREE_DEPTH = 64 };

typedef struct {
    int root;
    bool internal_storage;
    struct stat protected_dirs[3];
    const char *state;
    char lock_path[EC_PATH];
    char write_token[WEB_TOKEN_SIZE];
} web_share;

typedef int (*web_tree_visitor)(void *context, int parent, const char *name, const char *path,
                                const struct stat *info, bool leaving);

bool web_visible_name(const web_share *share, const char *name, bool at_root);
bool web_protected_entry(const web_share *share, const struct stat *info);
int web_open_shared(const web_share *share, const char *path, bool download);
int web_open_parent(const web_share *share, char *path, const char **name);
int web_tree(const web_share *share, int parent, const char *name, char *path, size_t capacity,
             bool archive, web_tree_visitor visit, void *context);
int web_remove(const web_share *share, int parent, const char *name);
int web_rename(const web_share *share, int parent, const char *old_name, const char *new_name);
int web_move_new(int parent, const char *source, const char *destination);
int web_prepare_archive(const web_share *share, int parent, const char *name);
int web_write_archive(FILE *out, FILE *index, const web_share *share, int parent, const char *name);

#endif
