/* Test-only subset of InkView; never used in the device target. */
#ifndef EC_TEST_INKVIEW_H
#define EC_TEST_INKVIEW_H
#include <stdbool.h>
bool IsFlightModeEnabled(void);
int SetFlightMode(bool);
int WiFiPower(int);
int NetConnectAsync(int (*)(int));
typedef struct { int size, bold; } ifont;
typedef struct { int x,y,w,h,flags; } irect;
typedef struct { unsigned short width,height,depth,scanline; unsigned char data[]; } ibitmap;
typedef struct icanvas_s icanvas;
typedef int (*iv_handler)(int,int,int);
#define BLACK 0
#define ICON_WARNING 1
#define ICON_INFORMATION 2
#define DGRAY 0x555555
#define LGRAY 0xaaaaaa
#define WHITE 0xffffff
#define ALIGN_LEFT 1
#define ALIGN_CENTER 2
#define VALIGN_MIDDLE 32
#define PANEL_DISABLED 0
#define DEFAULTFONT "test"
#define SYSTEMSCANNER "/ebrmain/bin/scanner.app"
#define KBD_NUMERIC 4
#define KBD_PASSWORD 0x100
#define KEY_BACK 27
#define EVT_INIT 1
#define EVT_SHOW 2
#define EVT_POINTERUP 3
#define EVT_KEYPRESS 4
#define EVT_HIDE 5
#define EVT_BACKGROUND 6
#define EVT_EXIT 7
#define EVT_REPAINT 43
#define EVT_ORIENTATION 32
#define EVT_ACTIVATE 38
#define EVT_FOCUS 36
#define EVT_FOREGROUND 151
ibitmap *GetResource(const char *, const ibitmap *);
int GetThemeInt(const char *,int);
int GetCaptionHeight(void);
void DrawApplicationCaption(const char *,const irect *);
void DrawBitmap(int,int,const ibitmap *);
void DimArea(int,int,int,int,int);
int ScreenWidth(void);
const char *GetDeviceModel(void);
const char *GetSoftwareVersion(void);
void Dialog(int,const char *,const char *,const char *,const char *,void (*)(int));
void OpenProgressbar(int,const char *,const char *,int,void (*)(int));
void UpdateProgressbar(const char *,int);
void CloseProgressbar(void);
void Message(int, const char *, const char *, int);
int ScreenHeight(void);
ifont *OpenFont(const char *,int,int);
void CloseFont(ifont *);
void SetFont(const ifont *,int);
void ClearScreen(void);
void SetCanvas(icanvas *);
void SetPanelType(int);
int GetPanelType(void);
void SetClip(int,int,int,int);
char *DrawTextRect(int,int,int,int,const char *,int);
void DrawRect(int,int,int,int,int);
void DrawLine(int,int,int,int,int);
void FillArea(int,int,int,int,int);
void FullUpdate(void);
void OpenKeyboard(const char *,char *,int,int,void (*)(char *));
void SetHardTimer(const char *,void (*)(void),int);
void ClearTimer(void (*)(void));
void CloseApp(void);
void InkViewMain(iv_handler);
#endif
