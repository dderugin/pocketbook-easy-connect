#include "ui.h"
#include <string.h>

static int viewport_width, viewport_height, caption_height;

static int screen_x(int logical_x) {
    return logical_x * viewport_width / UI_CANVAS_WIDTH;
}

static int screen_y(int logical_y) {
    return caption_height + (logical_y - UI_BODY_TOP) *
           (viewport_height - caption_height) / (UI_CANVAS_HEIGHT - UI_BODY_TOP);
}

static int screen_height(int logical_height) {
    return logical_height * (viewport_height - caption_height) /
           (UI_CANVAS_HEIGHT - UI_BODY_TOP);
}

static void draw_aligned(ui_rect bounds, const char *value, ifont *font, int color, int flags) {
    SetFont(font, color);
    DrawTextRect(screen_x(bounds.x), screen_y(bounds.y), screen_x(bounds.width),
                 screen_height(bounds.height), value, flags);
}

static void draw_text_in_rect(ui_rect bounds, const char *value, ifont *font, int color) {
    draw_aligned(bounds, value, font, color, ALIGN_LEFT);
}

static void draw_text(ui_text_id area, const char *value, ifont *font) {
    draw_text_in_rect(ui_text_bounds(area), value, font, BLACK);
}

bool ui_prepare_toolbar(ui_app *app) {
    ui_toolbar *bar = &app->toolbar;
    bar->home = GetResource("home", NULL);
    bar->wifi = GetResource("wifi", NULL);
    bar->refresh = GetResource("refresh", NULL);
    bar->diagnostics = GetResource("ci_diagnostic", NULL);
    bar->updates = GetResource("ci_search_for_updates", NULL);
    bar->version = GetResource("info", NULL);
    bar->height = GetCaptionHeight();
    bar->left_indent = GetThemeInt("application.caption.button.left.indent.horizontal", 0);
    bar->right_indent = GetThemeInt("application.caption.button.right.indent.horizontal", 0);
    if (!bar->home || !bar->wifi || !bar->refresh || !bar->diagnostics || !bar->updates || !bar->version || bar->height <= 0 ||
        bar->height >= app->screen_height) return false;
    bar->slot_width = bar->home->width;
    if (bar->wifi->width > bar->slot_width) bar->slot_width = bar->wifi->width;
    if (bar->refresh->width > bar->slot_width) bar->slot_width = bar->refresh->width;
    if (bar->diagnostics->width > bar->slot_width) bar->slot_width = bar->diagnostics->width;
    if (bar->updates->width > bar->slot_width) bar->slot_width = bar->updates->width;
    if (bar->version->width > bar->slot_width) bar->slot_width = bar->version->width;
    ui_rect title = ui_toolbar_title_bounds(app->screen_width, bar->height, bar->slot_width,
                                            bar->left_indent, bar->right_indent);
    return bar->slot_width > 0 && bar->left_indent >= 0 && bar->right_indent >= 0 &&
           title.width > 0 &&
           bar->home->height <= bar->height && bar->wifi->height <= bar->height && bar->refresh->height <= bar->height &&
           bar->diagnostics->height <= bar->height && bar->updates->height <= bar->height &&
           bar->version->height <= bar->height;
}

static void draw_native_icon(const ui_app *app, ui_control_id id, const ibitmap *bitmap) {
    const ui_toolbar *bar = &app->toolbar;
    ui_rect bounds = ui_toolbar_bounds(id, app->screen_width, bar->height,
                                       bar->slot_width, bar->left_indent, bar->right_indent);
    int x = bounds.x + (bounds.width - bitmap->width) / 2;
    int y = (bounds.height - bitmap->height) / 2;
    DrawBitmap(x, y, bitmap);
    if ((id == UI_REFRESH_LIBRARY && app->library_refresh) ||
        (id == UI_CONNECT_WIFI && (app->wifi_connecting || app->network_available)))
        DimArea(x, y, bitmap->width, bitmap->height, WHITE);
}

static void draw_toolbar(const ui_app *app) {
    const ui_toolbar *bar = &app->toolbar;
    ui_rect bounds = ui_toolbar_title_bounds(app->screen_width, bar->height, bar->slot_width,
                                             bar->left_indent, bar->right_indent);
    /* Keep the native title centered between two left and four right actions. */
    irect title = {bounds.x, bounds.y, bounds.width, bounds.height, ALIGN_CENTER | VALIGN_MIDDLE};
    DrawApplicationCaption("Easy Connect", &title);
    draw_native_icon(app, UI_EXIT, bar->home);
    draw_native_icon(app, UI_CONNECT_WIFI, bar->wifi);
    draw_native_icon(app, UI_REFRESH_LIBRARY, bar->refresh);
    draw_native_icon(app, UI_SAVE_DIAGNOSTICS, bar->diagnostics);
    draw_native_icon(app, UI_CHECK_UPDATES, bar->updates);
    draw_native_icon(app, UI_VERSION, bar->version);
}

static void draw_box(ui_rect bounds, bool filled, int color) {
    if (filled)
        FillArea(screen_x(bounds.x), screen_y(bounds.y), screen_x(bounds.width), screen_height(bounds.height), color);
    else
        DrawRect(screen_x(bounds.x), screen_y(bounds.y), screen_x(bounds.width), screen_height(bounds.height), color);
}

static void draw_button(ui_control_id id, const char *label, ifont *font, bool selected, bool editable) {
    ui_rect bounds = ui_control_bounds(id);
    draw_box(bounds, selected, selected || editable ? BLACK : LGRAY);
    bounds.x += 8;
    bounds.width -= 16;
    draw_aligned(bounds, label, font, selected ? WHITE : editable ? BLACK : DGRAY, ALIGN_CENTER | VALIGN_MIDDLE);
}

static void draw_setting(const ui_app *app, ui_control_id id, const char *label, const char *value, bool editable) {
    ui_rect bounds = ui_control_bounds(id);
    draw_box(bounds, false, editable ? BLACK : LGRAY);
    const int color = editable ? BLACK : DGRAY;
    const int edit_width = editable && bounds.width >= 300 ? 74 : 0;
    const ui_rect label_bounds = {bounds.x + 17, bounds.y + 8, bounds.width - 34 - edit_width, 23};
    const ui_rect value_bounds = {bounds.x + 17, bounds.y + 33, bounds.width - 34 - edit_width, bounds.height - 39};
    draw_text_in_rect(label_bounds, label, app->fonts.small, color);
    draw_text_in_rect(value_bounds, value, app->fonts.body, color);
    if (edit_width) {
        const ui_rect edit_bounds = {bounds.x + bounds.width - 90, bounds.y, 74, bounds.height};
        draw_aligned(edit_bounds, "Edit", app->fonts.body, BLACK, ALIGN_CENTER | VALIGN_MIDDLE);
    }
}

static void draw_navigation(const ui_app *app) {
    draw_toolbar(app);
    draw_text(UI_TEXT_NETWORK, app->network_available ? "Wi-Fi connected" : "Wi-Fi disconnected", app->fonts.small);
    draw_button(UI_SSH_TAB, "SSH", app->fonts.body, app->active_tab == UI_TAB_SSH, true);
    draw_button(UI_FTP_TAB, "FTP", app->fonts.body, app->active_tab == UI_TAB_FTP, true);
    draw_button(UI_WEB_TAB, "WEB", app->fonts.body, app->active_tab == UI_TAB_WEB, true);
}

static const char *password_status(const ui_app *app) {
    return ec_has_password(&app->config, ui_service_name(app->active_tab)) ? "Password: configured" : "Password: not set";
}

static void draw_home(const ui_app *app) {
    const ec_config *config = &app->config;
    ui_tab tab = app->active_tab;
    bool available = !*app->controller_error;
    bool running = available && ui_is_running(app, tab);
    const char *title = tab == UI_TAB_SSH ? "SSH remote access" :
                        tab == UI_TAB_FTP ? "FTP file transfer" : "Browser file access";
    draw_text(UI_TEXT_SERVICE_TITLE, title, app->fonts.title);
    ui_rect status = ui_text_bounds(UI_TEXT_SERVICE_STATUS);
    draw_box(status, running, BLACK);
    draw_aligned(status, !available ? "UNKNOWN" : running ? "RUNNING" : "STOPPED", app->fonts.small,
                 running ? WHITE : BLACK, ALIGN_CENTER | VALIGN_MIDDLE);

    draw_box(ui_text_bounds(UI_TEXT_CONNECTION_CARD), false, BLACK);
    const char *host = strcmp(config->bind_address, "0.0.0.0") ? config->bind_address : app->device_address;
    const char *ftp_user = config->ftp_auth == EC_FTP_ANONYMOUS ? "anonymous" : config->ftp_user;
    const char *address = "Waiting for Wi-Fi";
    char connection[192];
    if (app->network_available) {
        if (tab == UI_TAB_SSH)
            snprintf(connection, sizeof connection, "ssh -T -p %u %s@%s '/bin/sh -i'", config->ssh_port, app->ssh_user, host);
        else if (tab == UI_TAB_FTP)
            snprintf(connection, sizeof connection, "ftp://%s@%s:%u/", ftp_user, host, config->ftp_port);
        else
            snprintf(connection, sizeof connection, "http://%s:%u/", host, config->web_port);
        address = connection;
    }
    const char *address_label = tab == UI_TAB_SSH ? "Connection command" :
                                tab == UI_TAB_FTP ? "FTP address" : "Browser address";
    draw_text(UI_TEXT_ADDRESS_LABEL, address_label, app->fonts.body);
    draw_text(UI_TEXT_CONNECTION, address, strlen(address) > 40 ? app->fonts.body : app->fonts.title);
    ui_rect address_bounds = ui_text_bounds(UI_TEXT_CONNECTION);
    int line_y = screen_y(address_bounds.y + address_bounds.height + 8);
    DrawLine(screen_x(address_bounds.x), line_y, screen_x(address_bounds.x + address_bounds.width), line_y, BLACK);

    char sign_in[96], details[96];
    const char *hint;
    if (tab == UI_TAB_SSH) {
        const char *auth = config->auth == EC_KEYS ? "Public key" :
                           config->auth == EC_PASSWORD ? "Password" : "Key or password";
        snprintf(sign_in, sizeof sign_in, "%s", auth);
        if (config->auth == EC_PASSWORD) {
            hint = password_status(app);
        } else {
            snprintf(details, sizeof details, "Public keys: %u entries", ec_key_count(config));
            hint = details;
        }
    } else if (tab == UI_TAB_FTP) {
        snprintf(sign_in, sizeof sign_in, "Username: %s", ftp_user);
        if (config->ftp_auth == EC_FTP_ANONYMOUS) {
            hint = "Login as anonymous. Anyone on this Wi-Fi can access files.";
        } else {
            snprintf(details, sizeof details, "%s. FTP transfers are unencrypted.", password_status(app));
            hint = details;
        }
    } else if (config->web_auth == EC_WEB_BASIC) {
        snprintf(sign_in, sizeof sign_in, "Username: %s", config->web_user);
        hint = running ? "Open this address and sign in with your WEB password." :
               ec_has_password(config, "web") ? "Start WEB, then sign in with your WEB password." :
               "Set a password in Settings or tap Start WEB.";
    } else if (config->web_auth == EC_WEB_NONE) {
        snprintf(sign_in, sizeof sign_in, "No authentication");
        hint = "Anyone on this Wi-Fi can change shared files.";
    } else if (running) {
        snprintf(sign_in, sizeof sign_in, "Access code: %s", app->services.web_code);
        hint = "Open this address on the same Wi-Fi and enter the code.";
    } else {
        snprintf(sign_in, sizeof sign_in, "Access code appears after Start");
        hint = "Use a phone or laptop connected to the same Wi-Fi.";
    }
    draw_text(UI_TEXT_SIGN_IN, sign_in, strlen(sign_in) > 40 ? app->fonts.body : app->fonts.title);
    draw_text(UI_TEXT_CONNECTION_HINT, hint, app->fonts.body);

    char action[24];
    if (!available)
        snprintf(action, sizeof action, "Unavailable");
    else if (running || app->network_available)
        snprintf(action, sizeof action, "%s %s", running ? "Stop" : "Start", ui_tab_label(tab));
    else
        snprintf(action, sizeof action, "Connect Wi-Fi");
    draw_button(UI_SERVICE_TOGGLE, action, app->fonts.title, available, available);
    draw_button(UI_SERVICE_SETTINGS, "Settings", app->fonts.body, false, true);

    const char *summary_label = tab == UI_TAB_SSH ? "Device fingerprint" :
                                tab == UI_TAB_FTP ? "Starting folder" : "Shared folder";
    const char *summary = tab == UI_TAB_SSH ? app->fingerprint :
                          tab == UI_TAB_FTP ? config->ftp_root : config->web_root;
    draw_text(UI_TEXT_SUMMARY_LABEL, summary_label, app->fonts.body);
    draw_text(UI_TEXT_SUMMARY, summary, strlen(summary) > 40 ? app->fonts.body : app->fonts.title);
    if (tab == UI_TAB_SSH) {
        char transfers[320];
        if (app->network_available)
            snprintf(transfers, sizeof transfers, "SFTP and SCP\nsftp -P %u %s@%s\n"
                     "scp -P %u FILE %s@%s:/mnt/ext1/",
                     config->ssh_port, app->ssh_user, host,
                     config->ssh_port, app->ssh_user, host);
        else
            snprintf(transfers, sizeof transfers, "SFTP and SCP use your SSH sign-in method.");
        draw_text(UI_TEXT_SSH_SCP, transfers, app->fonts.small);
    }
}

static void draw_port(const ui_app *app, ui_control_id control, const char *label, unsigned port, bool editable) {
    char value[16];
    snprintf(value, sizeof value, "%u", port);
    draw_setting(app, control, label, value, editable);
}

static void draw_password_setting(const ui_app *app, ui_control_id control, bool editable) {
    bool configured = ec_has_password(&app->config, ui_service_name(app->active_tab));
    draw_button(control, configured ? "Change password" : "Set password", app->fonts.body, false, editable);
    draw_text(UI_TEXT_PASSWORD_STATUS, configured ? "Password: configured" : "Password: not set", app->fonts.small);
}

static void draw_ssh_settings(const ui_app *app, bool editable) {
    const ec_config *config = &app->config;
    draw_port(app, UI_SSH_PORT, "Port", config->ssh_port, editable);
    draw_button(UI_SSH_KEYS, "Public key", app->fonts.body, config->auth == EC_KEYS, editable);
    draw_button(UI_SSH_PASSWORD, "Password", app->fonts.body, config->auth == EC_PASSWORD, editable);
    draw_button(UI_SSH_BOTH, "Key or password", app->fonts.body, config->auth == EC_BOTH, editable);
    if (config->auth != EC_PASSWORD) {
        char status[64], path[EC_PATH + 64];
        snprintf(status, sizeof status, "Public keys: %u entries", ec_key_count(config));
        snprintf(path, sizeof path, "Copy .pub keys to:\n%s/authorized_keys", config->state);
        draw_text(UI_TEXT_AUTH_HINT, status, app->fonts.body);
        draw_text(UI_TEXT_SSH_KEY_PATH, path, app->fonts.small);
    } else {
        draw_text(UI_TEXT_AUTH_HINT, "Use your Easy Connect SSH password.", app->fonts.body);
    }
    if (config->auth != EC_KEYS) draw_password_setting(app, UI_SSH_SET_PASSWORD, editable);
}

static void draw_ftp_settings(const ui_app *app, bool editable) {
    const ec_config *config = &app->config;
    draw_setting(app, UI_FTP_ROOT, "Starting folder", config->ftp_root, editable);
    draw_port(app, UI_FTP_PORT, "Port", config->ftp_port, editable);
    draw_port(app, UI_FTP_PASSIVE_MIN, "First passive port", config->pasv_min, editable);
    draw_port(app, UI_FTP_PASSIVE_MAX, "Last passive port", config->pasv_max, editable);
    draw_button(UI_FTP_PASSWORD, "Password", app->fonts.body, config->ftp_auth == EC_FTP_PASSWORD, editable);
    draw_button(UI_FTP_ANONYMOUS, "No password", app->fonts.body, config->ftp_auth == EC_FTP_ANONYMOUS, editable);
    const char *hint = app->ftp_rootless ? "FTP is unencrypted. Account permissions also apply outside the starting folder." :
                       "FTP transfers are unencrypted.";
    draw_text(UI_TEXT_AUTH_HINT, hint, app->fonts.body);
    if (config->ftp_auth == EC_FTP_PASSWORD) draw_password_setting(app, UI_FTP_SET_PASSWORD, editable);
}

static void draw_web_settings(const ui_app *app, bool editable) {
    const ec_config *config = &app->config;
    draw_setting(app, UI_WEB_ROOT, "Shared folder", config->web_root, editable);
    draw_port(app, UI_WEB_PORT, "Port", config->web_port, editable);
    draw_button(UI_WEB_CODE, "Access code", app->fonts.body, config->web_auth == EC_WEB_CODE, editable);
    draw_button(UI_WEB_BASIC, "Basic Auth", app->fonts.body, config->web_auth == EC_WEB_BASIC, editable);
    draw_button(UI_WEB_NO_AUTH, "No authentication", app->fonts.body, config->web_auth == EC_WEB_NONE, editable);
    const char *hint = config->web_auth == EC_WEB_NONE ? "Anyone on this Wi-Fi can change shared files." :
                       config->web_auth == EC_WEB_BASIC ? "Your browser asks for the username and password below." :
                       "Easy Connect creates a new code each time WEB starts.";
    draw_text(UI_TEXT_AUTH_HINT, hint, app->fonts.body);
    if (config->web_auth == EC_WEB_BASIC) {
        char username[EC_WEB_USER_SIZE + 12];
        snprintf(username, sizeof username, "Username: %s", config->web_user);
        draw_button(UI_WEB_USER, username, app->fonts.body, false, editable);
        draw_password_setting(app, UI_WEB_SET_PASSWORD, editable);
    }
}

static void draw_settings(const ui_app *app) {
    ui_tab tab = app->active_tab;
    bool editable = !*app->controller_error && !ui_is_running(app, tab);
    char title[32];
    snprintf(title, sizeof title, "%s settings", ui_tab_label(tab));
    draw_text(UI_TEXT_SETTINGS_TITLE, title, app->fonts.title);
    draw_button(UI_SERVICE_DONE, "Done", app->fonts.body, false, true);
    draw_text(UI_TEXT_SHARING, tab == UI_TAB_SSH ? "Connection" : "Sharing", app->fonts.body);
    draw_text(UI_TEXT_AUTH_LABEL, "Sign-in method", app->fonts.body);

    if (tab == UI_TAB_SSH) draw_ssh_settings(app, editable);
    else if (tab == UI_TAB_FTP) draw_ftp_settings(app, editable);
    else draw_web_settings(app, editable);
}

static void draw_footer(const ui_app *app) {
    const char *notice = *app->controller_error ? app->controller_error : app->notices[app->active_tab];
    char message[64];
    if (!*notice && ui_is_running(app, app->active_tab)) {
        const char *service = ui_tab_label(app->active_tab);
        if (app->showing_settings)
            snprintf(message, sizeof message, "Stop %s to edit these settings.", service);
        else
            snprintf(message, sizeof message, "%s stays on when you close Easy Connect.", service);
        notice = message;
    }
    if (*notice) draw_text(UI_TEXT_NOTICE, notice, app->fonts.small);
}

void ui_draw(const ui_app *app) {
    if (app->modal || app->editor.field != UI_EDIT_NONE || !app->fonts.body) {
        return;
    }
    /* Firmware overlays can restore the system panel between frames. Disable
     * it before repainting so scanout and pointer coordinates share origin 0. */
    SetPanelType(PANEL_DISABLED);
    viewport_width = app->screen_width;
    viewport_height = app->screen_height;
    caption_height = app->toolbar.height;
    SetCanvas(NULL);
    SetClip(0, 0, viewport_width, viewport_height);
    ClearScreen();
    draw_navigation(app);
    if (app->showing_settings) draw_settings(app);
    else draw_home(app);
    draw_footer(app);
    FullUpdate();
}
