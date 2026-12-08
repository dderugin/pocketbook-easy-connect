#include "ui_layout.h"
#include <string.h>

enum {
    PAGE_MARGIN = 24,
    CONTENT_WIDTH = UI_CANVAS_WIDTH - 2 * PAGE_MARGIN,
    TAB_WIDTH = CONTENT_WIDTH / 3,
    TWO_COLUMN_GAP = 24,
    TWO_COLUMN_WIDTH = (CONTENT_WIDTH - TWO_COLUMN_GAP) / 2,
    THREE_COLUMN_GAP = 12,
    THREE_COLUMN_WIDTH = (CONTENT_WIDTH - 2 * THREE_COLUMN_GAP) / 3,
    COLUMN_LEFT = PAGE_MARGIN,
    COLUMN_MIDDLE = COLUMN_LEFT + THREE_COLUMN_WIDTH + THREE_COLUMN_GAP,
    COLUMN_RIGHT = COLUMN_MIDDLE + THREE_COLUMN_WIDTH + THREE_COLUMN_GAP,
    TWO_COLUMN_RIGHT = PAGE_MARGIN + TWO_COLUMN_WIDTH + TWO_COLUMN_GAP,
    TAB_TOP = 132,
    TAB_HEIGHT = 56,
    SHARING_TOP = 334,
    PORT_TOP = 424,
    AUTH_TOP = 553,
    AUTH_HEIGHT = 66,
    PASSWORD_TOP = 776
};

typedef enum {
    SCOPE_COMMON, SCOPE_HOME, SCOPE_SETTINGS, SCOPE_SSH, SCOPE_FTP, SCOPE_WEB
} control_scope;

typedef struct {
    const char *name;
    ui_rect bounds;
    control_scope scope;
} control_definition;

/* A control has one rectangle for both drawing and touch handling. */
static const control_definition controls[UI_CONTROL_COUNT] = {
    [UI_SSH_TAB] = {"ssh-tab", {PAGE_MARGIN, TAB_TOP, TAB_WIDTH, TAB_HEIGHT}, SCOPE_COMMON},
    [UI_FTP_TAB] = {"ftp-tab",
                    {PAGE_MARGIN + TAB_WIDTH, TAB_TOP, TAB_WIDTH, TAB_HEIGHT},
                    SCOPE_COMMON},
    [UI_WEB_TAB] = {"web-tab",
                    {PAGE_MARGIN + 2 * TAB_WIDTH, TAB_TOP, TAB_WIDTH, TAB_HEIGHT}, SCOPE_COMMON},
    [UI_SERVICE_TOGGLE] = {"service-toggle", {PAGE_MARGIN, 580, 436, 74}, SCOPE_HOME},
    [UI_SERVICE_SETTINGS] = {"settings", {476, 580, 220, 74}, SCOPE_HOME},
    [UI_SERVICE_DONE] = {"done", {522, 206, 174, 64}, SCOPE_SETTINGS},
    [UI_SSH_PORT] = {"ssh-port", {PAGE_MARGIN, SHARING_TOP, CONTENT_WIDTH, 78}, SCOPE_SSH},
    [UI_SSH_KEYS] = {"ssh-keys", {COLUMN_LEFT, AUTH_TOP, THREE_COLUMN_WIDTH, AUTH_HEIGHT}, SCOPE_SSH},
    [UI_SSH_PASSWORD] = {"ssh-password", {COLUMN_MIDDLE, AUTH_TOP, THREE_COLUMN_WIDTH, AUTH_HEIGHT}, SCOPE_SSH},
    [UI_SSH_BOTH] = {"ssh-both", {COLUMN_RIGHT, AUTH_TOP, THREE_COLUMN_WIDTH, AUTH_HEIGHT}, SCOPE_SSH},
    [UI_SSH_SET_PASSWORD] = {"ssh-set-password", {PAGE_MARGIN, PASSWORD_TOP, CONTENT_WIDTH, 68}, SCOPE_SSH},
    [UI_FTP_ROOT] = {"ftp-root", {PAGE_MARGIN, SHARING_TOP, CONTENT_WIDTH, 78}, SCOPE_FTP},
    [UI_FTP_PORT] = {"ftp-port", {COLUMN_LEFT, PORT_TOP, THREE_COLUMN_WIDTH, 68}, SCOPE_FTP},
    [UI_FTP_PASSIVE_MIN] = {"ftp-passive-min", {COLUMN_MIDDLE, PORT_TOP, THREE_COLUMN_WIDTH, 68}, SCOPE_FTP},
    [UI_FTP_PASSIVE_MAX] = {"ftp-passive-max", {COLUMN_RIGHT, PORT_TOP, THREE_COLUMN_WIDTH, 68}, SCOPE_FTP},
    [UI_FTP_PASSWORD] = {"ftp-password", {COLUMN_LEFT, AUTH_TOP, TWO_COLUMN_WIDTH, AUTH_HEIGHT}, SCOPE_FTP},
    [UI_FTP_ANONYMOUS] = {"ftp-anonymous", {TWO_COLUMN_RIGHT, AUTH_TOP, TWO_COLUMN_WIDTH, AUTH_HEIGHT}, SCOPE_FTP},
    [UI_FTP_SET_PASSWORD] = {"ftp-set-password", {PAGE_MARGIN, PASSWORD_TOP, CONTENT_WIDTH, 68}, SCOPE_FTP},
    [UI_WEB_ROOT] = {"web-root", {PAGE_MARGIN, SHARING_TOP, CONTENT_WIDTH, 78}, SCOPE_WEB},
    [UI_WEB_PORT] = {"web-port", {PAGE_MARGIN, PORT_TOP, CONTENT_WIDTH, 68}, SCOPE_WEB},
    [UI_WEB_CODE] = {"web-code", {COLUMN_LEFT, AUTH_TOP, THREE_COLUMN_WIDTH, AUTH_HEIGHT}, SCOPE_WEB},
    [UI_WEB_BASIC] = {"web-basic", {COLUMN_MIDDLE, AUTH_TOP, THREE_COLUMN_WIDTH, AUTH_HEIGHT}, SCOPE_WEB},
    [UI_WEB_NO_AUTH] = {"web-no-auth", {COLUMN_RIGHT, AUTH_TOP, THREE_COLUMN_WIDTH, AUTH_HEIGHT}, SCOPE_WEB},
    [UI_WEB_USER] = {"web-user", {PAGE_MARGIN, 696, CONTENT_WIDTH, 68}, SCOPE_WEB},
    [UI_WEB_SET_PASSWORD] = {"web-set-password", {PAGE_MARGIN, PASSWORD_TOP, CONTENT_WIDTH, 68}, SCOPE_WEB},
    [UI_CONNECT_WIFI] = {"connect-wifi", {0}, SCOPE_COMMON},
    [UI_SAVE_DIAGNOSTICS] = {"save-diagnostics", {0}, SCOPE_COMMON},
    [UI_REFRESH_LIBRARY] = {"refresh-library", {0}, SCOPE_COMMON},
    [UI_EXIT] = {"home", {0}, SCOPE_COMMON},
    [UI_CHECK_UPDATES] = {"check-updates", {0}, SCOPE_COMMON},
    [UI_VERSION] = {"version", {0}, SCOPE_COMMON}};

/* Text-only regions do not participate in hit testing. */
static const ui_rect text_regions[UI_TEXT_COUNT] = {
    [UI_TEXT_TITLE] = {104, 20, 428, 45},
    [UI_TEXT_NETWORK] = {PAGE_MARGIN, 88, CONTENT_WIDTH, 32},
    [UI_TEXT_SERVICE_TITLE] = {PAGE_MARGIN, 212, 456, 48},
    [UI_TEXT_SERVICE_STATUS] = {516, 214, 180, 39},
    [UI_TEXT_CONNECTION_CARD] = {PAGE_MARGIN, 277, CONTENT_WIDTH, 280},
    [UI_TEXT_ADDRESS_LABEL] = {48, 302, 624, 24},
    [UI_TEXT_CONNECTION] = {48, 334, 624, 51},
    [UI_TEXT_SIGN_IN] = {48, 408, 624, 68},
    [UI_TEXT_CONNECTION_HINT] = {48, 484, 624, 60},
    [UI_TEXT_SUMMARY_LABEL] = {PAGE_MARGIN, 704, CONTENT_WIDTH, 27},
    [UI_TEXT_SUMMARY] = {PAGE_MARGIN, 738, CONTENT_WIDTH, 92},
    [UI_TEXT_SETTINGS_TITLE] = {PAGE_MARGIN, 212, 456, 48},
    [UI_TEXT_SHARING] = {PAGE_MARGIN, 289, CONTENT_WIDTH, 35},
    [UI_TEXT_AUTH_LABEL] = {PAGE_MARGIN, 510, CONTENT_WIDTH, 34},
    [UI_TEXT_AUTH_HINT] = {PAGE_MARGIN, 632, CONTENT_WIDTH, 49},
    [UI_TEXT_SSH_KEY_PATH] = {PAGE_MARGIN, 692, CONTENT_WIDTH, 65},
    [UI_TEXT_PASSWORD_STATUS] = {PAGE_MARGIN, 849, CONTENT_WIDTH, 29},
    [UI_TEXT_SSH_SCP] = {PAGE_MARGIN, 837, CONTENT_WIDTH, 57},
    [UI_TEXT_NOTICE] = {PAGE_MARGIN, 900, CONTENT_WIDTH, 48}};

/* Toolbar geometry uses the firmware's physical pixels. Theme bitmaps are
 * drawn at their native size, independently of body scaling and orientation. */
ui_rect ui_toolbar_bounds(ui_control_id id, int screen_width, int caption_height,
                          int slot_width, int left_indent, int right_indent) {
    int x;
    switch (id) {
    case UI_EXIT: x = left_indent; break;
    case UI_CONNECT_WIFI: x = left_indent + slot_width; break;
    case UI_REFRESH_LIBRARY: x = screen_width - right_indent - 4 * slot_width; break;
    case UI_SAVE_DIAGNOSTICS: x = screen_width - right_indent - 3 * slot_width; break;
    case UI_CHECK_UPDATES: x = screen_width - right_indent - 2 * slot_width; break;
    case UI_VERSION: x = screen_width - right_indent - slot_width; break;
    default: return (ui_rect){0};
    }
    return (ui_rect){x, 0, slot_width, caption_height};
}

bool ui_control_in_toolbar(ui_control_id id) {
    return id >= UI_CONNECT_WIFI && id <= UI_VERSION;
}

ui_rect ui_toolbar_title_bounds(int screen_width, int caption_height, int slot_width,
                                 int left_indent, int right_indent) {
    int reserve = right_indent + UI_TOOLBAR_RIGHT_BUTTONS * slot_width;
    if (left_indent + 2 * slot_width > reserve) reserve = left_indent + 2 * slot_width;
    return (ui_rect){reserve, 0, screen_width - 2 * reserve, caption_height};
}

ui_rect ui_control_bounds(ui_control_id id) {
    if (id <= UI_CONTROL_NONE || id >= UI_CONTROL_COUNT) {
        return (ui_rect){0};
    }
    if (ui_control_in_toolbar(id))
        return ui_toolbar_bounds(id, UI_CANVAS_WIDTH, UI_BODY_TOP, 64, 0, 8);
    return controls[id].bounds;
}

ui_rect ui_text_bounds(ui_text_id id) {
    if (id < 0 || id >= UI_TEXT_COUNT) {
        return (ui_rect){0};
    }
    if (id == UI_TEXT_TITLE)
        return ui_toolbar_title_bounds(UI_CANVAS_WIDTH, UI_BODY_TOP, 64, 0, 8);
    return text_regions[id];
}

const char *ui_control_name(ui_control_id id) {
    if (id <= UI_CONTROL_NONE || id >= UI_CONTROL_COUNT) {
        return NULL;
    }
    return controls[id].name;
}

ui_control_id ui_control_named(const char *name) {
    /* Preserve the old automation control name after replacing Exit with Home. */
    if (!strcmp(name, "exit")) return UI_EXIT;
    for (ui_control_id id = UI_CONTROL_NONE + 1; id < UI_CONTROL_COUNT; ++id) {
        if (!strcmp(controls[id].name, name)) {
            return id;
        }
    }
    return UI_CONTROL_NONE;
}

bool ui_control_visible(ui_control_id id, ui_tab tab, const ec_config *config, bool settings) {
    if (id <= UI_CONTROL_NONE || id >= UI_CONTROL_COUNT) return false;
    switch (controls[id].scope) {
    case SCOPE_COMMON:
        return true;
    case SCOPE_HOME:
        return !settings;
    case SCOPE_SETTINGS:
        return settings;
    case SCOPE_SSH:
        return settings && tab == UI_TAB_SSH && (id != UI_SSH_SET_PASSWORD || config->auth != EC_KEYS);
    case SCOPE_FTP:
        return settings && tab == UI_TAB_FTP && (id != UI_FTP_SET_PASSWORD || config->ftp_auth != EC_FTP_ANONYMOUS);
    case SCOPE_WEB:
        return settings && tab == UI_TAB_WEB &&
               ((id != UI_WEB_USER && id != UI_WEB_SET_PASSWORD) || config->web_auth == EC_WEB_BASIC);
    }
    return false;
}

bool ui_rect_contains(ui_rect rect, int x, int y) {
    return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

ui_control_id ui_hit_test(ui_tab tab, const ec_config *config, bool settings, int x, int y) {
    for (ui_control_id id = UI_CONTROL_NONE + 1; id < UI_CONTROL_COUNT; ++id) {
        if (ui_control_visible(id, tab, config, settings) && ui_rect_contains(ui_control_bounds(id), x, y)) {
            return id;
        }
    }
    return UI_CONTROL_NONE;
}
