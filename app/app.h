/* PEAK for the M-VAVE FM-1: the app's half of the contract with fm1-base (device/unity.c, host/plat_host.c) */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PEAK"
#define APP_SPLASH_RGB RGB(255, 132, 24)
#define APP_BLOCK 128u                   /* frames a block: 2.9 ms */
#define APP_CANVAS_PX (240u * 96u)
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h) */
#define APP_SPLASH
#define APP_REDRAW
#define APP_OVERLOAD

/* what is kept in the flash: the settings, the panel's calibration, four banks of eight patches, and the
 * sequencer's sixteen patterns, four an object */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BANK0, OBJ_BANK1, OBJ_BANK2, OBJ_BANK3, OBJ_SEQ0, OBJ_SEQ1, OBJ_SEQ2, OBJ_SEQ3, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xD4000u, 0xD6000u, 0xD8000u, 0xDA000u, 0xCC000u, 0xCE000u, 0xD0000u, 0xD2000u}

/* the backup over USB: everything the user made. A restore borrows the RAM of the user's patches, read again after it */
#define APP_BACKUP_OBJS {OBJ_BANK0, OBJ_BANK1, OBJ_BANK2, OBJ_BANK3, OBJ_SEQ0, OBJ_SEQ1, OBJ_SEQ2, OBJ_SEQ3, OBJ_SETTINGS}
#define APP_BACKUP_MAGIC 0x4B414550u     /* "PEAK" */
#define APP_BACKUP_VERSION 1
#define APP_BACKUP_WHAT "replaces your patches, patterns and settings"
#define APP_BACKUP_BUF bank_ram
int app_backup_playing(void);
void app_backup_flush(void);
void app_backup_hold(int on);
void app_backup_restored(void);

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
const int32_t *app_usb_capture(const int32_t *lr, uint32_t n);
void app_log(void (*line)(const char *t));
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_splash(void);
void app_redraw(void);
void app_overload(void);

#define FM1B_ERASE_SLICED 1               /* the flash is written in slices: the sound goes on while it saves */
#define APP_LOG                          /* a readout of its state over USB (tools/fm1_remote.py log) */
#define APP_USB_CAPTURE                  /* the computer records without the metronome */
#define APP_HOST_EXPECT
#define APP_HOST_REBOOT
int app_expect(const char *what, int *got);
void app_host_reboot(void);
