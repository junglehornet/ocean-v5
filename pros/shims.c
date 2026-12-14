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

extern void task_notify_when_deleting(task_t target_task, task_t task_to_notify,
                                      uint32_t value, notify_action_e_t notify_action);

struct ocean_join_ctx {
    task_t target;
    volatile int finished;
};

static void ocean_join_waiter(void* arg) {
    struct ocean_join_ctx* ctx = (struct ocean_join_ctx*)arg;
    task_notify_when_deleting(ctx->target, NULL, 1, E_NOTIFY_ACTION_INCR);
    for (;;) {
        task_state_e_t st = task_get_state(ctx->target);
        if (st == E_TASK_STATE_DELETED || st == E_TASK_STATE_INVALID) {
            break;
        }
        if (task_notify_take(true, 20) != 0) {
            break;
        }
    }
    __atomic_store_n(&ctx->finished, 1, __ATOMIC_RELEASE);
}

void ocean_task_join(task_t task) {
    if (!task || task == task_get_current()) {
        return;
    }
    task_state_e_t st = task_get_state(task);
    if (st == E_TASK_STATE_DELETED || st == E_TASK_STATE_INVALID) {
        return;
    }
    struct ocean_join_ctx ctx = { .target = task, .finished = 0 };
    uint32_t prio = task_get_priority(NULL);
    task_t waiter = task_create(ocean_join_waiter, &ctx, prio, TASK_STACK_DEPTH_MIN, "ocean_join");
    if (!waiter) {
        for (;;) {
            st = task_get_state(task);
            if (st == E_TASK_STATE_DELETED || st == E_TASK_STATE_INVALID) {
                break;
            }
            delay(5);
        }
        return;
    }
    while (!__atomic_load_n(&ctx.finished, __ATOMIC_ACQUIRE)) {
        delay(2);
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

// ---- Vision read_by_size shim ---------------------------------------------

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
