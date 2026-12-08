/* LAN file browser and HTTP request handler. */
#include "web_files.h"
#include "web_script.h"
#include "web_style.h"
#include "../adapters/password.h"
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

enum { WEB_WORKERS = 4, WEB_REQUEST_SIZE = EC_PATH * 3 + 4096, WEB_MAX_ENTRIES = 4096 };

static const char hex[] = "0123456789abcdef";
static const char page_start[] =
    "<!doctype html><html lang=\"en\"><meta charset=\"utf-8\">"
    "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
    "<title>PocketBook files · Easy Connect</title>"
    "<style>";

typedef struct {
    web_share share;
    ec_web_auth auth;
    const char *username;
    ec_password_verifier password;
    char code[EC_WEB_CODE_SIZE];
    char token[WEB_TOKEN_SIZE];
} web_server;

typedef struct {
    char *name;
    bool directory;
    off_t size;
} web_entry;

static bool random_hex(char *out, size_t size) {
    unsigned char bytes[16];
    size_t count = (size - 1) / 2;
    if (RAND_bytes(bytes, (int)count) != 1) return false;
    for (size_t i = 0; i < count; ++i) {
        out[2 * i] = hex[bytes[i] >> 4];
        out[2 * i + 1] = hex[bytes[i] & 15];
    }
    out[size - 1] = 0;
    return true;
}

static void headers(FILE *out, const char *status, const char *type) {
    fprintf(out, "HTTP/1.0 %s\r\nContent-Type: %s\r\nConnection: close\r\n"
            "Cache-Control: no-store\r\nReferrer-Policy: no-referrer\r\n"
            "X-Content-Type-Options: nosniff\r\n"
            "Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'; "
            "script-src 'self'; connect-src 'self'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'\r\n", status, type);
}

static void html_shell(FILE *out) {
    fputs(page_start, out);
    fputs(web_style, out);
    fputs("</style><body><header class=\"site-header\"><div class=\"frame\">"
          "<a class=\"brand\" href=\"/\"><span class=\"brand-mark\" aria-hidden=\"true\"></span>"
          "Easy Connect</a></div></header><main class=\"frame\">", out);
}

static void html_start(FILE *out, const char *status) {
    headers(out, status, "text/html; charset=utf-8");
    fputs("\r\n", out);
    html_shell(out);
}

static void error_page(FILE *out, const char *status, const char *message) {
    html_start(out, status);
    fprintf(out, "<section class=\"notice\"><h1>%s</h1><p><a href=\"/\">Back to PocketBook files"
            "</a></p></section></main>", message);
}

static void login_page(FILE *out, bool invalid) {
    html_start(out, invalid ? "403 Forbidden" : "200 OK");
    fputs("<section class=\"notice\"><h1>Connect to PocketBook</h1>"
          "<p>Enter the access code shown on the PocketBook’s WEB tab.</p>"
          "<form action=\"/unlock\" method=\"post\">", out);
    if (invalid) fputs("<p class=\"error\" role=\"alert\">Check the code on your PocketBook and try again.</p>", out);
    fputs("<label class=\"field\">Access code"
          "<input name=\"code\" id=\"code\" required maxlength=\"12\" autocomplete=\"one-time-code\" "
          "autocapitalize=\"none\" spellcheck=\"false\" type=\"password\"></label>"
          "<button type=\"submit\">Browse files</button></form></section></main>", out);
}

static void html_text(FILE *out, const char *name) {
    for (; *name; ++name) {
        switch (*name) {
        case '&': fputs("&amp;", out); break;
        case '<': fputs("&lt;", out); break;
        case '>': fputs("&gt;", out); break;
        case '"': fputs("&quot;", out); break;
        default: fputc((unsigned char)*name, out); break;
        }
    }
}

static void url_text(FILE *out, const char *name, bool keep_slash) {
    for (const unsigned char *c = (const unsigned char *)name; *c; ++c) {
        if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') ||
            (*c >= '0' && *c <= '9') || strchr("-_.~", *c) || (keep_slash && *c == '/'))
            fputc(*c, out);
        else
            fprintf(out, "%%%02X", (unsigned)*c);
    }
}

static int hex_value(unsigned char c) {
    const char *digit = c ? strchr(hex, c >= 'A' && c <= 'F' ? c + ('a' - 'A') : c) : NULL;
    return digit ? (int)(digit - hex) : -1;
}

static bool decode_path(char *out, const char *encoded) {
    size_t length = 0;
    while (*encoded) {
        unsigned char c = (unsigned char)*encoded++;
        if (c == '%') {
            if (!encoded[0] || !encoded[1]) return false;
            int first = hex_value((unsigned char)encoded[0]), second = hex_value((unsigned char)encoded[1]);
            if (first < 0 || second < 0) return false;
            c = (unsigned char)(first * 16 + second);
            encoded += 2;
            if (c == '/') return false;
        }
        if (!c || c == '\\' || length == EC_PATH - 1) return false;
        out[length++] = (char)c;
    }
    out[length] = 0;
    return !length || out[length - 1] != '/';
}

static int compare_entries(const void *left, const void *right) {
    const web_entry *a = left, *b = right;
    if (a->directory != b->directory) return a->directory ? -1 : 1;
    int order = strcasecmp(a->name, b->name);
    return order ? order : strcmp(a->name, b->name);
}

static void breadcrumbs(FILE *out, const char *path) {
    if (!*path) return;
    fputs("<nav aria-label=\"Folder path\"><a href=\"/\">Storage</a>", out);
    char trail[EC_PATH];
    strcpy(trail, path);
    char *segment = trail;
    while (true) {
        char *slash = strchr(segment, '/');
        if (!slash) break;
        *slash = 0;
        fputs("<span aria-hidden=\"true\">/</span><a href=\"/files/", out);
        url_text(out, trail, true);
        fputs("\">", out);
        html_text(out, segment);
        fputs("</a>", out);
        *slash = '/';
        segment = slash + 1;
    }
    fputs("</nav>", out);
}

static void entry_path(FILE *out, const char *path, const char *name) {
    if (*path) {
        url_text(out, path, true);
        fputc('/', out);
    }
    url_text(out, name, false);
}

static void entry_row(FILE *out, const char *path, const web_entry *entry) {
    fprintf(out, "<li data-folder=\"%d\" data-path=\"", entry->directory);
    entry_path(out, path, entry->name);
    fprintf(out, "\"><a class=\"item-link\" href=\"/%s/", entry->directory ? "files" : "download");
    entry_path(out, path, entry->name);
    fprintf(out, "\" aria-label=\"%s ", entry->directory ? "Open folder" : "Download");
    html_text(out, entry->name);
    fprintf(out, "\"><span class=\"item-label\"><span class=\"kind %s\" aria-hidden=\"true\"></span>"
            "<span class=\"name\">", entry->directory ? "folder" : "file");
    html_text(out, entry->name);
    fputs("</span></span><span class=\"meta\">", out);
    if (entry->directory) fputs("Folder", out);
    else if (entry->size >= 1024 * 1024) fprintf(out, "%.1f MB", (double)entry->size / (1024 * 1024));
    else if (entry->size >= 1024) fprintf(out, "%.1f KB", (double)entry->size / 1024);
    else fprintf(out, "%jd B", (intmax_t)entry->size);
    fprintf(out, "</span><span class=\"item-action\" aria-hidden=\"true\"><span class=\"item-glyph\">%s</span>"
            "<span class=\"item-action-text\">%s</span></span></a>"
            "<button type=\"button\" class=\"item-actions\" aria-haspopup=\"dialog\" aria-label=\"Actions for ",
            entry->directory ? "›" : "↓", entry->directory ? "Open" : "Download");
    html_text(out, entry->name);
    fputs("\">⋯</button></li>", out);
}

static void manager_controls(FILE *out, const web_share *share, const char *path, bool has_entries) {
    fprintf(out, "<div id=\"manager\" class=\"toolbar\" data-token=\"%s\" data-path=\"", share->write_token);
    url_text(out, path, true);
    fputs("\">", out);
    if (has_entries)
        fputs("<div class=\"search-box\" hidden><input type=\"search\" id=\"folder-search\" autocomplete=\"off\" "
              "aria-label=\"Search this folder\" placeholder=\"Search this folder\"></div>", out);
    fputs("<div class=\"actions\">"
          "<label class=\"upload\"><span aria-hidden=\"true\">↑</span>Upload files"
          "<input type=\"file\" id=\"files\" multiple></label>"
          "<label class=\"upload secondary\">Upload folder"
          "<input type=\"file\" id=\"folder\" webkitdirectory multiple></label>"
          "<button type=\"button\" class=\"secondary\" id=\"new-folder\">"
          "<span aria-hidden=\"true\">＋</span>New folder</button></div></div>"
          "<p id=\"status\" class=\"feedback\" role=\"status\"></p>"
          "<progress id=\"upload-progress\" aria-label=\"Upload progress\" hidden></progress>"
          "<dialog id=\"edit\" aria-labelledby=\"edit-title\"><form>"
          "<h2 id=\"edit-title\"></h2><p role=\"status\"></p>"
          "<div class=\"actions\"><a href=\"/\">Download ZIP</a>"
          "<button type=\"button\" class=\"secondary rename\">Rename</button>"
          "<button type=\"button\" class=\"secondary remove\">Remove</button></div>"
          "<label class=\"field\">Name<input required maxlength=\"255\"></label>"
          "<div class=\"dialog-buttons\"><button type=\"button\" class=\"secondary cancel\">Cancel</button>"
          "<button type=\"submit\">Save</button></div></form></dialog>"
          "<script src=\"/manage.js\" defer></script>", out);
}

static void directory_page(FILE *out, const web_share *share, const char *path, int fd) {
    DIR *dir = fdopendir(fd);
    if (!dir) {
        close(fd);
        error_page(out, "500 Internal Server Error", "Couldn’t open this folder");
        return;
    }
    web_entry *entries = calloc(WEB_MAX_ENTRIES, sizeof *entries);
    size_t count = 0;
    bool incomplete = false;
    if (entries) {
        while (true) {
            errno = 0;
            struct dirent *entry = readdir(dir);
            if (!entry) {
                incomplete = errno != 0;
                break;
            }
            struct stat info;
            if (!web_visible_name(share, entry->d_name, !*path) ||
                fstatat(fd, entry->d_name, &info, AT_SYMLINK_NOFOLLOW) ||
                (!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode)) || web_protected_entry(share, &info))
                continue;
            if (count == WEB_MAX_ENTRIES || !(entries[count].name = strdup(entry->d_name))) {
                incomplete = true;
                break;
            }
            entries[count].directory = S_ISDIR(info.st_mode);
            entries[count++].size = info.st_size;
        }
        qsort(entries, count, sizeof *entries, compare_entries);
    } else {
        incomplete = true;
    }
    closedir(dir);

    html_start(out, "200 OK");
    fputs("<header class=\"folder-header\">", out);
    breadcrumbs(out, path);
    fputs("<h1>", out);
    const char *name = strrchr(path, '/');
    html_text(out, name ? name + 1 : (*path ? path : "PocketBook files"));
    fprintf(out, "</h1><p id=\"item-count\" class=\"item-count\" aria-live=\"polite\">"
            "%zu %s</p></header><section class=\"file-panel\" aria-label=\"Files and folders\">",
            count, count == 1 ? "item" : "items");
    manager_controls(out, share, path, count != 0);
    if (count) {
        fputs("<div class=\"columns\" aria-hidden=\"true\"><span>Name</span><span>Details</span></div>"
              "<ul class=\"list\" aria-label=\"Files and folders\">", out);
        for (size_t i = 0; i < count && !ferror(out); ++i) entry_row(out, path, &entries[i]);
        fputs("</ul><div class=\"empty\" id=\"no-matches\" hidden><p>No matching files or folders.</p>"
              "<button type=\"button\" class=\"secondary\">Clear search</button></div>", out);
    } else if (!incomplete) {
        fputs("<div class=\"empty\"><p>This folder is empty.</p></div>", out);
    }
    if (incomplete) fputs("<p class=\"warning\">Some items couldn’t be listed.</p>", out);
    fputs("</section></main>", out);
    for (size_t i = 0; i < count; ++i) free(entries[i].name);
    free(entries);
}

static void attachment(FILE *out, const char *name) {
    fputs("Content-Disposition: attachment; filename=\"", out);
    for (const unsigned char *c = (const unsigned char *)name; *c; ++c)
        fputc(*c >= 32 && *c < 127 && *c != '"' && *c != '%' ? *c : '_', out);
    fputs("\"; filename*=UTF-8''", out);
    url_text(out, name, false);
    fputs("\r\n\r\n", out);
}

static void download_archive(FILE *out, const web_share *share, char *path) {
    const char *name;
    int parent = web_open_parent(share, path, &name);
    if (parent < 0 || web_prepare_archive(share, parent, name)) {
        const char *message = errno == EFBIG ? "This folder is too large to download as a ZIP" :
                                             "Folder unavailable";
        if (parent >= 0) close(parent);
        error_page(out, "422 Unprocessable Content", message);
        return;
    }
    FILE *index = tmpfile();
    if (!index) {
        close(parent);
        error_page(out, "507 Insufficient Storage", "Couldn’t prepare the ZIP download");
        return;
    }

    char filename[EC_PATH + 4];
    snprintf(filename, sizeof filename, "%s.zip", name);
    headers(out, "200 OK", "application/zip");
    attachment(out, filename);
    if (web_write_archive(out, index, share, parent, name))
        fprintf(stderr, "WEB archive interrupted: %s\n", strerror(errno));
    fclose(index);
    close(parent);
}

static void download_file(FILE *out, const char *path, int fd) {
    struct stat info;
    if (fstat(fd, &info) || info.st_size < 0) {
        error_page(out, "500 Internal Server Error", "Couldn’t read this file");
        return;
    }
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    headers(out, "200 OK", "application/octet-stream");
    fprintf(out, "Content-Length: %jd\r\n", (intmax_t)info.st_size);
    attachment(out, name);

    char buffer[16384];
    off_t remaining = info.st_size;
    while (remaining > 0) {
        size_t size = remaining < (off_t)sizeof buffer ? (size_t)remaining : sizeof buffer;
        ssize_t got = read(fd, buffer, size);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0 || fwrite(buffer, 1, (size_t)got, out) != (size_t)got) break;
        remaining -= got;
    }
}

static bool has_session(const char *cookies, const char *token) {
    const char prefix[] = "ec_web=";
    while (*cookies) {
        cookies += strspn(cookies, " \t;");
        size_t length = strcspn(cookies, ";");
        if (length == sizeof prefix - 1 + WEB_TOKEN_SIZE - 1 &&
            !strncmp(cookies, prefix, sizeof prefix - 1) &&
            !CRYPTO_memcmp(cookies + sizeof prefix - 1, token, WEB_TOKEN_SIZE - 1))
            return true;
        cookies += length;
    }
    return false;
}

static ssize_t receive_with_deadline(int fd, void *buffer, size_t size, const struct timespec *start) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) return -1;
    long remaining = 5000 - (now.tv_sec - start->tv_sec) * 1000 -
                     (now.tv_nsec - start->tv_nsec) / 1000000;
    struct pollfd read_fd = {.fd = fd, .events = POLLIN};
    if (remaining <= 0 || poll(&read_fd, 1, (int)remaining) <= 0) return -1;
    return recv(fd, buffer, size, 0);
}

/* Only accept the numeric address reached by this connection. The app displays
 * this address, so it works without relying on DNS or accepting arbitrary hosts. */
static bool local_host(int fd, const char *host) {
    struct sockaddr_in local;
    socklen_t size = sizeof local;
    char address[INET_ADDRSTRLEN], authority[INET_ADDRSTRLEN + 7];
    if (getsockname(fd, (struct sockaddr *)&local, &size) ||
        !inet_ntop(AF_INET, &local.sin_addr, address, sizeof address))
        return false;
    snprintf(authority, sizeof authority, "%s:%u", address, (unsigned)ntohs(local.sin_port));
    if (!strcmp(host, authority) || !strcmp(host, address)) return true;
    if (local.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) return false;
    snprintf(authority, sizeof authority, "localhost:%u", (unsigned)ntohs(local.sin_port));
    return !strcasecmp(host, authority) || !strcasecmp(host, "localhost");
}

typedef struct {
    int fd;
    const char *buffered;
    size_t available;
    uint64_t remaining;
} web_body;

static ssize_t body_read(web_body *body, void *target, size_t capacity) {
    if (body->remaining < capacity) capacity = (size_t)body->remaining;
    if (!capacity) return 0;
    ssize_t count;
    if (body->available) {
        size_t size = capacity < body->available ? capacity : body->available;
        memcpy(target, body->buffered, size);
        body->buffered += size;
        body->available -= size;
        count = (ssize_t)size;
    } else {
        struct timespec start;
        if (clock_gettime(CLOCK_MONOTONIC, &start)) return -1;
        count = receive_with_deadline(body->fd, target, capacity, &start);
        if (count <= 0) {
            errno = ETIMEDOUT;
            return -1;
        }
    }
    body->remaining -= (uint64_t)count;
    return count;
}

static int body_text(web_body *body, char *out, size_t size) {
    if (body->remaining >= size) return -1;
    size_t used = 0;
    while (body->remaining) {
        ssize_t count = body_read(body, out + used, size - used - 1);
        if (count < 0 || memchr(out + used, 0, (size_t)count)) return -1;
        used += (size_t)count;
    }
    out[used] = 0;
    return 0;
}

static void change_response(FILE *out, const char *status, const char *message) {
    headers(out, status, "text/plain; charset=utf-8");
    if (*message) fprintf(out, "Content-Length: %zu\r\n", strlen(message));
    fprintf(out, "\r\n%s", message);
}

static volatile sig_atomic_t upload_cancelled;

static void cancel_upload(int signal_number) {
    (void)signal_number;
    upload_cancelled = 1;
}

static int upload_file(int parent, const char *name, web_body *body) {
    struct stat target;
    if (!fstatat(parent, name, &target, AT_SYMLINK_NOFOLLOW)) {
        errno = EEXIST;
        return -1;
    }
    if (errno != ENOENT) return -1;
    char random[WEB_TOKEN_SIZE], temporary[sizeof random + 16];
    if (!random_hex(random, sizeof random)) {
        errno = EIO;
        return -1;
    }
    snprintf(temporary, sizeof temporary, ".ec-upload-%s", random);
    struct sigaction action = {.sa_handler = cancel_upload}, previous;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGTERM, &action, &previous)) return -1;
    int fd = openat(parent, temporary, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    int error = fd < 0 ? errno : 0;
    if (fd >= 0) {
        char buffer[16384];
        while (body->remaining && !upload_cancelled) {
            ssize_t count = body_read(body, buffer, sizeof buffer);
            if (count < 0) {
                error = errno;
                break;
            }
            for (ssize_t position = 0; position < count && !upload_cancelled;) {
                ssize_t written = write(fd, buffer + position, (size_t)(count - position));
                if (written < 0 && errno == EINTR) continue;
                if (written <= 0) {
                    error = written < 0 ? errno : EIO;
                    break;
                }
                position += written;
            }
            if (error) break;
        }
        if (!error && !upload_cancelled && fsync(fd)) error = errno;
        if (close(fd) && !error) error = errno;
        if (upload_cancelled) error = ECANCELED;
        if (!error && web_move_new(parent, temporary, name)) error = errno;
        if (error) unlinkat(parent, temporary, 0);
    }
    sigaction(SIGTERM, &previous, NULL);
    errno = error;
    return error ? -1 : 0;
}

static bool new_item_name(const web_share *share, const char *name, bool at_root) {
    if (!web_visible_name(share, name, at_root)) return false;
    size_t length = strlen(name);
    return name[length - 1] != '.' && name[length - 1] != ' ';
}

static void file_change(FILE *out, const web_share *share, char *path, const char *action,
                        web_body *body) {
    const char *name;
    int lock = open(share->lock_path, O_WRONLY | O_CREAT | O_NOFOLLOW, 0600);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB)) {
        if (lock >= 0) close(lock);
        change_response(out, "409 Conflict", "Another change is in progress. Try again.");
        return;
    }
    int parent = web_open_parent(share, path, &name);
    int result = -1;
    if (parent >= 0) {
        if (!strcmp(action, "upload")) {
            if (new_item_name(share, name, name == path)) result = upload_file(parent, name, body);
            else errno = EINVAL;
        } else if (!strcmp(action, "rename")) {
            char replacement[256];
            if (body_text(body, replacement, sizeof replacement) ||
                !new_item_name(share, replacement, name == path))
                errno = EINVAL;
            else
                result = web_rename(share, parent, name, replacement);
        } else if (body->remaining) {
            errno = EINVAL;
        } else if (!strcmp(action, "mkdir")) {
            if (new_item_name(share, name, name == path)) result = mkdirat(parent, name, 0755);
            else errno = EINVAL;
            /* Reusing an existing folder lets a batch add new files to it. */
            if (result && errno == EEXIST) {
                int existing = web_open_shared(share, path, false);
                if (existing >= 0) {
                    close(existing);
                    result = 0;
                } else {
                    errno = EEXIST;
                }
            }
        } else {
            result = web_remove(share, parent, name);
        }
    }
    int error = errno;
    if (parent >= 0) close(parent);
    close(lock);
    if (!result) {
        change_response(out, "204 No Content", "");
    } else if (error == EEXIST || error == ENOTEMPTY) {
        change_response(out, "409 Conflict", "An item already has that name or the folder changed. Refresh and try again.");
    } else if (error == ENOSPC || error == EDQUOT) {
        change_response(out, "507 Insufficient Storage", "The PocketBook is out of free space.");
    } else if (error == EINVAL || error == ENAMETOOLONG) {
        change_response(out, "400 Bad Request", "Choose a valid file or folder name.");
    } else if (error == EACCES || error == EPERM || error == EROFS) {
        change_response(out, "403 Forbidden", "This file or folder is protected or read-only.");
    } else if (error == ENOENT || error == ENOTDIR || error == ELOOP) {
        change_response(out, "404 Not Found", "This file or folder is unavailable.");
    } else {
        change_response(out, "500 Internal Server Error", "The change couldn’t be completed. Refresh to check the folder.");
    }
}

static bool basic_matches(const web_server *server, const char *value) {
    if (!value || strncasecmp(value, "Basic ", 6)) return false;
    value += 6;
    value += strspn(value, " ");
    size_t length = strcspn(value, " \t");
    enum { MAX_CREDENTIAL_BYTES = EC_WEB_USER_SIZE + EC_PASSWORD_MAX_BYTES };
    if (!length || length % 4 || length > 4 * ((MAX_CREDENTIAL_BYTES + 2) / 3) ||
        value[length + strspn(value + length, " \t")])
        return false;
    size_t base64 = strspn(value, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/");
    if (base64 > length || length - base64 > 2) return false;
    for (size_t i = base64; i < length; ++i)
        if (value[i] != '=') return false;

    unsigned char decoded[MAX_CREDENTIAL_BYTES + 2];
    int count = EVP_DecodeBlock(decoded, (const unsigned char *)value, (int)length);
    bool valid = false;
    if (count > 0) {
        size_t used = (size_t)count - (length - base64);
        unsigned char *separator = memchr(decoded, ':', used);
        size_t user_length = strlen(server->username);
        if (separator && (size_t)(separator - decoded) == user_length &&
            !memcmp(decoded, server->username, user_length)) {
            size_t password_length = used - user_length - 1;
            valid = password_length >= EC_PASSWORD_MIN_BYTES && password_length <= EC_PASSWORD_MAX_BYTES;
            for (size_t i = user_length + 1; valid && i < used; ++i)
                valid = decoded[i] >= 32 && decoded[i] != 127;
            if (valid) valid = ec_password_verify(&server->password, (const char *)separator + 1, password_length);
        }
    }
    OPENSSL_cleanse(decoded, sizeof decoded);
    return valid;
}

static void basic_prompt(FILE *out) {
    headers(out, "401 Unauthorized", "text/html; charset=utf-8");
    fputs("WWW-Authenticate: Basic realm=\"Easy Connect\", charset=\"UTF-8\"\r\n\r\n", out);
    html_shell(out);
    fputs("<section class=\"notice\"><h1>Sign in to PocketBook</h1>"
          "<p>Use the username and password set on the WEB tab.</p></section></main>", out);
}

static void handle_request(FILE *out, const web_server *server, const web_share *share) {
    char request[WEB_REQUEST_SIZE], *separator = NULL;
    size_t used = 0;
    struct timespec start;
    if (clock_gettime(CLOCK_MONOTONIC, &start)) return;
    int fd = fileno(out);
    while (!separator && used < sizeof request - 1) {
        ssize_t got = receive_with_deadline(fd, request + used, sizeof request - 1 - used, &start);
        if (got <= 0) return;
        used += (size_t)got;
        request[used] = 0;
        separator = strstr(request, "\r\n\r\n");
    }
    if (!separator) {
        error_page(out, "400 Bad Request", "Invalid request");
        return;
    }
    const char *body_start = separator + 4;
    separator[2] = 0;
    char *header = strstr(request, "\r\n");
    *header = 0;
    header += 2;
    char *target = strchr(request, ' ');
    if (!target) goto bad_request;
    *target++ = 0;
    char *version = strchr(target, ' ');
    if (!version) goto bad_request;
    *version++ = 0;
    if ((strcmp(version, "HTTP/1.0") && strcmp(version, "HTTP/1.1")) || *target != '/')
        goto bad_request;
    bool authorized = server->auth == EC_WEB_NONE, has_length = false, has_host = false, write_token = false;
    char *authorization = NULL;
    bool expect_continue = false;
    uint64_t length = 0;
    while (*header) {
        char *next = strstr(header, "\r\n");
        if (!next) goto bad_request;
        *next = 0;
        char *value = strchr(header, ':');
        if (!value) goto bad_request;
        *value++ = 0;
        value += strspn(value, " \t");
        if (!strcasecmp(header, "Host")) {
            if (has_host || !local_host(fd, value)) goto bad_request;
            has_host = true;
        }
        if (!strcasecmp(header, "Transfer-Encoding")) goto bad_request;
        if (!strcasecmp(header, "Content-Length")) {
            if (has_length || !*value || value[strspn(value, "0123456789")]) goto bad_request;
            errno = 0;
            length = strtoull(value, NULL, 10);
            if (errno) goto bad_request;
            has_length = true;
        }
        if (server->auth == EC_WEB_CODE && !strcasecmp(header, "Cookie") && has_session(value, server->token))
            authorized = true;
        if (server->auth == EC_WEB_BASIC && !strcasecmp(header, "Authorization")) {
            if (authorization) goto bad_request;
            authorization = value;
        }
        if (!strcasecmp(header, "X-Easy-Connect") && strlen(value) == WEB_TOKEN_SIZE - 1 &&
            !CRYPTO_memcmp(value, share->write_token, WEB_TOKEN_SIZE - 1))
            write_token = true;
        if (!strcasecmp(header, "Expect")) {
            if (strcasecmp(value, "100-continue")) goto bad_request;
            expect_continue = true;
        }
        header = next + 2;
    }

    if (!has_host && !strcmp(version, "HTTP/1.1")) goto bad_request;
    if (server->auth == EC_WEB_BASIC) {
        authorized = basic_matches(server, authorization);
        if (authorization) OPENSSL_cleanse(authorization, strlen(authorization));
        if (!authorized) {
            basic_prompt(out);
            return;
        }
    }
    web_body body = {.fd = fd, .buffered = body_start, .remaining = length,
                     .available = used - (size_t)(body_start - request)};
    if (body.available > length) goto bad_request;
    bool post = !strcmp(request, "POST");
    if (post && server->auth == EC_WEB_CODE && !strcmp(target, "/unlock")) {
        const size_t code_size = EC_WEB_CODE_SIZE - 1;
        char entered[5 + EC_WEB_CODE_SIZE];
        if (length != 5 + code_size || body_text(&body, entered, sizeof entered)) {
            login_page(out, true);
            return;
        }
        for (size_t i = 5; i < length; ++i)
            if (entered[i] >= 'A' && entered[i] <= 'F') entered[i] += 'a' - 'A';
        if (memcmp(entered, "code=", 5) || CRYPTO_memcmp(entered + 5, server->code, code_size)) {
            login_page(out, true);
            return;
        }
        headers(out, "303 See Other", "text/plain; charset=utf-8");
        fprintf(out, "Location: /\r\nSet-Cookie: ec_web=%s; Path=/; HttpOnly; SameSite=Strict\r\n"
                "Content-Length: 0\r\n\r\n", server->token);
        return;
    }
    if (post) {
        if (!authorized || !has_host || !write_token) {
            change_response(out, "403 Forbidden", "Open the PocketBook browser page and try again.");
            return;
        }
        const char *actions[] = {"mkdir", "upload", "rename", "remove"};
        for (size_t i = 0; i < sizeof actions / sizeof actions[0]; ++i) {
            size_t prefix = strlen(actions[i]);
            if (strncmp(target + 1, actions[i], prefix) || target[prefix + 1] != '/') continue;
            if (length >= UINT32_MAX) {
                change_response(out, "413 Content Too Large", "This file is too large to upload.");
                return;
            }
            char path[EC_PATH];
            if (!decode_path(path, target + prefix + 2) || !*path) goto bad_request;
            if (expect_continue && (!strcmp(actions[i], "upload") || !strcmp(actions[i], "rename"))) {
                fputs("HTTP/1.1 100 Continue\r\n\r\n", out);
                if (fflush(out)) return;
            }
            file_change(out, share, path, actions[i], &body);
            return;
        }
        change_response(out, "405 Method Not Allowed", "This action is unavailable.");
        return;
    }
    if (strcmp(request, "GET") || length) {
        error_page(out, "405 Method Not Allowed", "This action is unavailable");
        return;
    }
    if (!authorized) {
        login_page(out, false);
        return;
    }
    if (!strcmp(target, "/manage.js")) {
        headers(out, "200 OK", "text/javascript; charset=utf-8");
        fputs("\r\n", out);
        fputs(web_script, out);
        return;
    }
    if (!strncmp(target, "/archive/", 9)) {
        char path[EC_PATH];
        if (!decode_path(path, target + 9) || !*path) goto bad_request;
        download_archive(out, share, path);
        return;
    }

    bool download = !strncmp(target, "/download/", 10);
    const char *encoded = download ? target + 10 : !strncmp(target, "/files/", 7) ? target + 7 :
                          !strcmp(target, "/") ? target + 1 : NULL;
    char path[EC_PATH];
    if (encoded && decode_path(path, encoded) && (!download || *path)) {
        int entry = web_open_shared(share, path, download);
        if (entry >= 0) {
            if (download) {
                download_file(out, path, entry);
                close(entry);
            } else {
                directory_page(out, share, path, entry);
            }
            return;
        }
    }
    error_page(out, "404 Not Found", "File or folder unavailable");
    return;

bad_request:
    error_page(out, "400 Bad Request", "Invalid request");
}

static void bind_lifetime(pid_t parent) {
#ifdef __linux__
    if (prctl(PR_SET_PDEATHSIG, SIGTERM) || getppid() != parent) _exit(1);
#else
    (void)parent;
#endif
}

static volatile sig_atomic_t web_stopping;

static void stop_listener(int signal_number) {
    (void)signal_number;
    web_stopping = 1;
}

static void serve(int listener, const web_server *server) {
    const web_share *share = &server->share;
    struct sigaction action = {.sa_handler = stop_listener};
    sigemptyset(&action.sa_mask);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGHUP, &action, NULL);
    signal(SIGPIPE, SIG_IGN);
    /* Bound concurrent transfers and reap workers even while the listener is idle. */
    unsigned workers = 0;
    const pid_t parent = getpid();
    while (!web_stopping) {
        while (waitpid(-1, NULL, WNOHANG) > 0) --workers;
        struct pollfd read_fd = {.fd = listener, .events = POLLIN};
        if (workers == WEB_WORKERS) read_fd.fd = -1;
        if (poll(&read_fd, 1, 200) <= 0 || web_stopping) continue;
        int client = accept(listener, NULL, NULL);
        if (client < 0) {
            if (errno == EINTR || errno == ECONNABORTED || errno == EAGAIN) continue;
            break;
        }
        pid_t worker = fork();
        if (!worker) {
            signal(SIGTERM, SIG_DFL);
            signal(SIGINT, SIG_DFL);
            signal(SIGHUP, SIG_DFL);
            if (web_stopping) _exit(0);
            bind_lifetime(parent);
            close(listener);
            if (fcntl(client, F_SETFL, 0)) _exit(1);
            struct timeval timeout = {15, 0};
            setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
            FILE *out = fdopen(client, "w");
            if (out) {
                web_share current = *share;
                struct stat state;
                if (!stat(share->state, &state)) current.protected_dirs[1] = state;
                handle_request(out, server, &current);
                fclose(out);
            }
            _exit(0);
        }
        close(client);
        if (worker > 0) ++workers;
    }
    close(listener);
    if (workers) {
        kill(-parent, SIGTERM);
        while (waitpid(-1, NULL, 0) > 0 || errno == EINTR) {}
    }
}

static int load_web_password(const ec_config *config, ec_password_verifier *password) {
    if (!ec_has_password(config, "web"))
        return ec_error("Set a WEB password before starting Basic Auth.");
    char source[EC_PATH], staged[EC_PATH];
    if (ec_path(source, sizeof source, config->state, EC_WEB_PASSWORD_FILE) ||
        ec_path(staged, sizeof staged, config->runtime, EC_WEB_PASSWORD_FILE) ||
        ec_copy_private(source, staged, 1))
        return -1;
    int loaded = ec_password_load(staged, password);
    if (unlink(staged)) return ec_error("Could not remove the staged WEB password verifier.");
    if (!loaded) return ec_error("WEB password is invalid. Set it again in the WEB tab.");
    return 0;
}

int ec_web_start(const ec_config *config, ec_services *services) {
    if (services->web) return ec_error("WEB already running");
    if (config->web_port == config->ssh_port || config->web_port == config->ftp_port ||
        (config->web_port >= config->pasv_min && config->web_port <= config->pasv_max))
        return ec_error("WEB port overlaps an SSH or FTP port. Choose another port.");

    web_server server = {.auth = config->web_auth, .username = config->web_user};
    web_share *share = &server.share;
    char canonical[EC_PATH];
    if (!realpath(config->web_root, canonical)) return ec_error("Choose an existing folder to share.");
    share->state = config->state;
    if (ec_path(share->lock_path, sizeof share->lock_path, config->runtime, "web-write.lock")) return -1;
    share->internal_storage = !strcmp(canonical, EC_WEB_ROOT);
    const char *private_paths[] = {config->root, config->state};
    for (size_t i = 0; i < sizeof private_paths / sizeof private_paths[0]; ++i) {
        char private_dir[EC_PATH];
        if (realpath(private_paths[i], private_dir)) {
            size_t length = strlen(private_dir);
            if (!strncmp(canonical, private_dir, length) &&
                (length == 1 || !canonical[length] || canonical[length] == '/'))
                return ec_error("Choose a folder outside Easy Connect’s installation and state folders.");
            (void)stat(private_dir, &share->protected_dirs[i]);
        }
    }
    if (!random_hex(share->write_token, sizeof share->write_token) ||
        (server.auth == EC_WEB_CODE && (!random_hex(server.code, sizeof server.code) ||
                                        !random_hex(server.token, sizeof server.token))))
        return ec_error("Could not generate WEB access credentials.");
    if (server.auth == EC_WEB_BASIC && load_web_password(config, &server.password)) return -1;
    share->root = open(canonical, O_RDONLY | O_NOFOLLOW | O_DIRECTORY);
    if (share->root < 0) return ec_error("Cannot open WEB folder: %s", strerror(errno));
    if (share->internal_storage)
        (void)fstatat(share->root, "system", &share->protected_dirs[2], AT_SYMLINK_NOFOLLOW);

    int listener = socket(AF_INET, SOCK_STREAM, 0);
    int reuse = 1;
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons((unsigned short)config->web_port)};
    inet_pton(AF_INET, config->bind_address, &address.sin_addr);
    if (listener < 0 || setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse) ||
        bind(listener, (struct sockaddr *)&address, sizeof address) || listen(listener, 8) || fcntl(listener, F_SETFL, O_NONBLOCK)) {
        int error = errno;
        if (listener >= 0) close(listener);
        close(share->root);
        return ec_error("Cannot open WEB port %u: %s", config->web_port, strerror(error));
    }

    pid_t parent = getpid();
    pid_t pid = fork();
    if (!pid) {
        setpgid(0, 0);
        signal(SIGINT, SIG_DFL);
        signal(SIGTERM, SIG_DFL);
        signal(SIGHUP, SIG_DFL);
        bind_lifetime(parent);
        if (ec_close_extra_fds(listener, share->root)) _exit(1);
        serve(listener, &server);
        _exit(1);
    }
    OPENSSL_cleanse(&server.password, sizeof server.password);
    close(listener);
    close(share->root);
    if (pid < 0) return ec_error("Could not start WEB: %s", strerror(errno));
    setpgid(pid, pid);
    services->web = pid;
    memcpy(services->web_code, server.code, sizeof services->web_code);
    printf("web listening on %s:%u\n", config->bind_address, config->web_port);
    fflush(stdout);
    return 0;
}
