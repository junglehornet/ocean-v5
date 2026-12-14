// ARM-compiled C shims for ocean-v5.
//
// 1. Aggregate sensor ABI shims: Ocean emits wasm32 LLVM IR, which lowers
//    2-4 double struct returns/arguments to sret/byval pointers. On ARMv7-A
//    hard-float (AAPCS VFP), PROS passes/returns these homogeneous
//    floating-point aggregates (HFAs) directly in VFP registers (d0-d3).
//    These shims translate between pointer-based Ocean calls and PROS's
//    by-value C ABI.
// 2. PROS 4.2.2 bug workarounds:
//    - ocean_task_join: avoids PROS's task_join returning early or consuming
//      unrelated notifications on the calling task.
//    - ocean_screen_print / ocean_screen_print_at: calls VEXos display
//      functions directly with "%s" to avoid PROS's double-formatting bug
//      and vasprintf memory leak.
//    - ocean_vision_read_by_size: rebases output indices and bounds counts
//      to avoid PROS's out-of-bounds writes and uint8_t loop wraparound.

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "pros/error.h"
#include "pros/gps.h"
#include "pros/imu.h"
#include "pros/optical.h"
#include "pros/rtos.h"
#include "pros/screen.h"
#include "pros/vision.h"

// ---- IMU HFA shims --------------------------------------------------------

void ocean_imu_get_quaternion(uint8_t port, quaternion_s_t* out) {
    if (!out) return;
    *out = imu_get_quaternion(port);
}

void ocean_imu_get_euler(uint8_t port, euler_s_t* out) {
    if (!out) return;
    *out = imu_get_euler(port);
}

void ocean_imu_get_gyro_rate(uint8_t port, imu_gyro_s_t* out) {
    if (!out) return;
    *out = imu_get_gyro_rate(port);
}

void ocean_imu_get_accel(uint8_t port, imu_accel_s_t* out) {
    if (!out) return;
    *out = imu_get_accel(port);
}

int32_t ocean_imu_set_euler(uint8_t port, const euler_s_t* target) {
    if (!target) return PROS_ERR;
    return imu_set_euler(port, *target);
}

// ---- Optical HFA shim -----------------------------------------------------

void ocean_optical_get_rgb(uint8_t port, optical_rgb_s_t* out) {
    if (!out) return;
    *out = optical_get_rgb(port);
}

// ---- GPS HFA shims --------------------------------------------------------

void ocean_gps_get_offset(uint8_t port, gps_position_s_t* out) {
    if (!out) return;
    *out = gps_get_offset(port);
}

void ocean_gps_get_position(uint8_t port, gps_position_s_t* out) {
    if (!out) return;
    *out = gps_get_position(port);
}

void ocean_gps_get_orientation(uint8_t port, gps_orientation_s_t* out) {
    if (!out) return;
    *out = gps_get_orientation(port);
}

void ocean_gps_get_gyro_rate(uint8_t port, gps_gyro_s_t* out) {
    if (!out) return;
    *out = gps_get_gyro_rate(port);
}

void ocean_gps_get_accel(uint8_t port, gps_accel_s_t* out) {
    if (!out) return;
    *out = gps_get_accel(port);
}

// ---- RTOS task_join shim --------------------------------------------------

struct ocean_task_status {
    task_t xHandle;
    const char* pcTaskName;
    uint32_t xTaskNumber;
    task_state_e_t eCurrentState;
    uint32_t uxCurrentPriority;
    uint32_t uxBasePriority;
    uint32_t ulRunTimeCounter;
    void* pxStackBase;
    uint16_t usStackHighWaterMark;
};

extern uint32_t uxTaskGetSystemState(struct ocean_task_status* const pxTaskStatusArray,
                                     const uint32_t uxArraySize,
                                     uint32_t* const pulTotalRunTime);

// Snapshot live tasks via uxTaskGetSystemState without dereferencing `task`.
// Returns 1 if `task` is alive, 0 if deleted/absent, or -1 if the snapshot
// could not be taken and should be retried.
static int ocean_find_live_task(task_t task, bool match_id, uint32_t expected_id, uint32_t* out_id) {
    struct ocean_task_status stack_buf[24];
    for (int attempt = 0; attempt < 4; attempt++) {
        uint32_t needed = task_get_count() + (4u << attempt);
        struct ocean_task_status* buf = stack_buf;
        uint32_t cap = 24;
        if (needed > cap) {
            buf = (struct ocean_task_status*)malloc((size_t)needed * sizeof(struct ocean_task_status));
            if (!buf) {
                return -1;
            }
            cap = needed;
        }
        uint32_t n = uxTaskGetSystemState(buf, cap, NULL);
        int found = -1;
        if (n > 0) {
            found = 0;
            for (uint32_t i = 0; i < n; i++) {
                if (buf[i].xHandle == task &&
                    buf[i].eCurrentState != E_TASK_STATE_DELETED &&
                    (!match_id || buf[i].xTaskNumber == expected_id)) {
                    if (out_id) {
                        *out_id = buf[i].xTaskNumber;
                    }
                    found = 1;
                    break;
                }
            }
        }
        if (buf != stack_buf) {
            free(buf);
        }
        if (found >= 0) {
            return found;
        }
    }
    return -1;
}

void ocean_task_join(task_t task) {
    task_t caller = task_get_current();
    if (!task || !caller || task == caller) {
        return;
    }
    uint32_t target_id = 0;
    int alive = ocean_find_live_task(task, false, 0, &target_id);
    while (alive < 0) {
        delay(5);
        alive = ocean_find_live_task(task, false, 0, &target_id);
    }
    if (alive == 0) {
        return;
    }
    for (;;) {
        delay(5);
        alive = ocean_find_live_task(task, true, target_id, NULL);
        if (alive == 0) {
            return;
        }
    }
}

// ---- Screen print shims ---------------------------------------------------

extern void vexDisplayVString(const int32_t nLineNumber, const char* format, va_list args);
extern void vexDisplayVBigString(const int32_t nLineNumber, const char* format, va_list args);
extern void vexDisplayVCenteredString(const int32_t nLineNumber, const char* format, va_list args);
extern void vexDisplayVBigCenteredString(const int32_t nLineNumber, const char* format, va_list args);
extern void vexDisplayVSmallStringAt(const int32_t xpos, const int32_t ypos, const char* format, va_list args);
extern void vexDisplayVStringAt(const int32_t xpos, const int32_t ypos, const char* format, va_list args);
extern void vexDisplayVBigStringAt(const int32_t xpos, const int32_t ypos, const char* format, va_list args);

static void ocean_vdisplay_line(text_format_e_t txt_fmt, int32_t line, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    switch (txt_fmt) {
    case E_TEXT_SMALL:
    case E_TEXT_MEDIUM:
        vexDisplayVString(line, fmt, args);
        break;
    case E_TEXT_LARGE:
        vexDisplayVBigString(line, fmt, args);
        break;
    case E_TEXT_MEDIUM_CENTER:
        vexDisplayVCenteredString(line, fmt, args);
        break;
    case E_TEXT_LARGE_CENTER:
        vexDisplayVBigCenteredString(line, fmt, args);
        break;
    default:
        vexDisplayVString(line, fmt, args);
        break;
    }
    va_end(args);
}

static void ocean_vdisplay_at(text_format_e_t txt_fmt, int32_t x, int32_t y, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    switch (txt_fmt) {
    case E_TEXT_SMALL:
        vexDisplayVSmallStringAt(x, y, fmt, args);
        break;
    case E_TEXT_MEDIUM:
    case E_TEXT_MEDIUM_CENTER:
        vexDisplayVStringAt(x, y, fmt, args);
        break;
    case E_TEXT_LARGE:
    case E_TEXT_LARGE_CENTER:
        vexDisplayVBigStringAt(x, y, fmt, args);
        break;
    default:
        vexDisplayVStringAt(x, y, fmt, args);
        break;
    }
    va_end(args);
}

uint32_t ocean_screen_print(int32_t txt_fmt, int16_t line, const char* text) {
    if (!text) return PROS_ERR;
    ocean_vdisplay_line((text_format_e_t)txt_fmt, (int32_t)line, "%s", text);
    return 1;
}

uint32_t ocean_screen_print_at(int32_t txt_fmt, int16_t x, int16_t y, const char* text) {
    if (!text) return PROS_ERR;
    ocean_vdisplay_at((text_format_e_t)txt_fmt, (int32_t)x, (int32_t)y, "%s", text);
    return 1;
}

// ---- Vision batch-read shims ----------------------------------------------

int32_t ocean_vision_read_by_size(uint8_t port, uint32_t size_id, uint32_t object_count,
                                  vision_object_s_t* object_arr) {
    if (!object_arr || object_count == 0) {
        return 0;
    }
    if (object_count > 255) {
        object_count = 255;
    }
    for (uint32_t i = 0; i < object_count; i++) {
        object_arr[i].signature = VISION_OBJECT_ERR_SIG;
    }
    int32_t total = vision_get_object_count(port);
    if (total == PROS_ERR) {
        return PROS_ERR;
    }
    if (total < 0 || (uint32_t)total <= size_id) {
        return 0;
    }
    uint32_t avail = (uint32_t)total - size_id;
    uint32_t limit = avail < object_count ? avail : object_count;
    int32_t written = 0;
    for (uint32_t i = 0; i < limit; i++) {
        vision_object_s_t obj = vision_get_by_size(port, size_id + i);
        if (obj.signature == VISION_OBJECT_ERR_SIG) {
            break;
        }
        object_arr[written++] = obj;
    }
    return written;
}

static int32_t ocean_vision_read_filtered(uint8_t port, uint32_t size_id, uint32_t filter_sig,
                                          uint32_t object_count, vision_object_s_t* object_arr) {
    if (!object_arr || object_count == 0) {
        return 0;
    }
    if (object_count > 255) {
        object_count = 255;
    }
    for (uint32_t i = 0; i < object_count; i++) {
        object_arr[i].signature = VISION_OBJECT_ERR_SIG;
    }
    int32_t total = vision_get_object_count(port);
    if (total == PROS_ERR) {
        return PROS_ERR;
    }
    if (total <= 0) {
        return 0;
    }
    uint32_t count = (uint32_t)total;
    uint32_t matched = 0;
    uint32_t written = 0;
    for (uint32_t i = 0; i < count && written < object_count; i++) {
        vision_object_s_t obj = vision_get_by_size(port, i);
        if (obj.signature == VISION_OBJECT_ERR_SIG) {
            break;
        }
        if (obj.signature == filter_sig) {
            if (matched >= size_id) {
                object_arr[written++] = obj;
            }
            matched++;
        }
    }
    return (int32_t)written;
}

int32_t ocean_vision_read_by_sig(uint8_t port, uint32_t size_id, uint32_t sig_id,
                                 uint32_t object_count, vision_object_s_t* object_arr) {
    if (sig_id == 0 || sig_id > 7) {
        return PROS_ERR;
    }
    return ocean_vision_read_filtered(port, size_id, sig_id, object_count, object_arr);
}

int32_t ocean_vision_read_by_code(uint8_t port, uint32_t size_id, vision_color_code_t color_code,
                                  uint32_t object_count, vision_object_s_t* object_arr) {
    return ocean_vision_read_filtered(port, size_id, (uint32_t)color_code, object_count, object_arr);
}
