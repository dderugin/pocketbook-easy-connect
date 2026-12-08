#ifndef EASY_CONNECT_UI_LAYOUT_H
#define EASY_CONNECT_UI_LAYOUT_H

#include "ec.h"
#include <stdbool.h>

/* Geometry uses logical pixels; the InkView adapter scales to the device. */
enum {
    UI_CANVAS_WIDTH = 720,
    UI_CANVAS_HEIGHT = 960,
    UI_BODY_TOP = 80,
    UI_BODY_FONT_SIZE = 20,
    UI_SMALL_FONT_PERCENT = 80,
    UI_TITLE_FONT_PERCENT = 150,
    UI_TOOLBAR_RIGHT_BUTTONS = 4,
    UI_STATUS_REFRESH_MS = 1000
};

typedef enum { UI_TAB_SSH, UI_TAB_FTP, UI_TAB_WEB, UI_TAB_COUNT } ui_tab;

typedef struct {
    int x;
    int y;
    int width;
    int height;
} ui_rect;

typedef enum {
    UI_CONTROL_NONE,
    UI_SSH_TAB,
    UI_FTP_TAB,
    UI_WEB_TAB,
    UI_SERVICE_TOGGLE,
    UI_SERVICE_SETTINGS,
    UI_SERVICE_DONE,
    UI_SSH_KEYS,
    UI_SSH_PASSWORD,
    UI_SSH_BOTH,
    UI_SSH_PORT,
    UI_SSH_SET_PASSWORD,
    UI_FTP_PASSWORD,
    UI_FTP_ANONYMOUS,
    UI_FTP_PORT,
    UI_FTP_PASSIVE_MIN,
    UI_FTP_PASSIVE_MAX,
    UI_FTP_ROOT,
    UI_FTP_SET_PASSWORD,
    UI_WEB_PORT,
    UI_WEB_ROOT,
    UI_WEB_CODE,
    UI_WEB_BASIC,
    UI_WEB_USER,
    UI_WEB_SET_PASSWORD,
    UI_WEB_NO_AUTH,
    UI_CONNECT_WIFI,
    UI_SAVE_DIAGNOSTICS,
    UI_REFRESH_LIBRARY,
    UI_EXIT,
    UI_CHECK_UPDATES,
    UI_VERSION,
    UI_CONTROL_COUNT
} ui_control_id;

typedef enum {
    UI_TEXT_TITLE,
    UI_TEXT_NETWORK,
    UI_TEXT_SERVICE_TITLE,
    UI_TEXT_SERVICE_STATUS,
    UI_TEXT_CONNECTION_CARD,
    UI_TEXT_ADDRESS_LABEL,
    UI_TEXT_CONNECTION,
    UI_TEXT_SIGN_IN,
    UI_TEXT_CONNECTION_HINT,
    UI_TEXT_SUMMARY_LABEL,
    UI_TEXT_SUMMARY,
    UI_TEXT_SETTINGS_TITLE,
    UI_TEXT_SHARING,
    UI_TEXT_AUTH_LABEL,
    UI_TEXT_AUTH_HINT,
    UI_TEXT_SSH_KEY_PATH,
    UI_TEXT_PASSWORD_STATUS,
    UI_TEXT_SSH_SCP,
    UI_TEXT_NOTICE,
    UI_TEXT_COUNT
} ui_text_id;

bool ui_control_in_toolbar(ui_control_id id);
ui_rect ui_toolbar_title_bounds(int screen_width, int caption_height, int slot_width,
                                 int left_indent, int right_indent);
ui_rect ui_toolbar_bounds(ui_control_id id, int screen_width, int caption_height,
                          int slot_width, int left_indent, int right_indent);
ui_rect ui_control_bounds(ui_control_id id);
ui_rect ui_text_bounds(ui_text_id id);
ui_control_id ui_control_named(const char *name);
const char *ui_control_name(ui_control_id id);
bool ui_control_visible(ui_control_id id, ui_tab tab, const ec_config *config, bool settings);
bool ui_rect_contains(ui_rect rect, int x, int y);
ui_control_id ui_hit_test(ui_tab tab, const ec_config *config, bool settings, int x, int y);

#endif
