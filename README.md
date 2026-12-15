# ocean-v5

Ocean bindings for the [PROS 4](https://pros.cs.purdue.edu/) VEX V5 SDK. Each V5
device is an Ocean struct with methods. The methods call PROS's C API through
`extern` declarations.

```ocean
import "github.com/junglehornet/ocean-v5/lvgl";
import "github.com/junglehornet/ocean-v5/pros";

left := pros.NewMotorGroup(-1, -2, -3);      // negative port = reversed
left.SetGearing(pros.Gearset.Blue);
master := pros.Master();
left.Move(master.Analog(pros.Analog.LeftY));
if (master.NewPress(pros.Button.A)) clamp.Toggle();

scr := lvgl.ScreenActive();
btn, _ := lvgl.NewLabeledButton(scr, "Select Auton");
btn.Center();
btn.AddEventCb(&extern.onAutonClick, lvgl.EventClicked, zero(*void));
```

## Layout

| File | Wraps |
| --- | --- |
| `pros/motor.oc` | `Motor`, `BrakeMode`, `Gearset`, `EncoderUnits` (`motors.h`) |
| `pros/motor_group.oc` | `MotorGroup`, written in Ocean (PROS has no C motor-group API) |
| `pros/controller.oc` | `Controller`, `Analog`, `Button` (`misc.h`) |
| `pros/imu.oc` | `Imu`, `ImuQuaternion`, `ImuEuler`, `ImuGyro`, `ImuAccel`, `ImuOrientation` (`imu.h`) |
| `pros/sensors.oc` | `Rotation`, `Distance`, `Optical`, `OpticalRgb`, `OpticalRaw`, `OpticalGesture` |
| `pros/gps.oc` | `Gps`, `GpsPosition`, `GpsStatus`, `GpsOrientation`, `GpsGyro`, `GpsAccel` (`gps.h`) |
| `pros/vision.oc` | `Vision`, `VisionObject`, `VisionSignature`, `VisionColorCode` (`vision.h`) |
| `pros/ai_vision.oc` | `AiVision`, `AiVisionObject`, `AiVisionColor`, `AiVisionCode` (`ai_vision.h`) |
| `pros/link.oc` | `Link`, `LinkType` (`link.h`) |
| `pros/serial.oc` | `Serial` (`serial.h`) |
| `pros/adi.oc` | `AdiPort`, `AdiDigitalOut`/`Pneumatic`, `AdiDigitalIn`, `AdiAnalogIn`, `AdiMotor`, `AdiEncoder`, `AdiUltrasonic`, `AdiGyro`, `AdiPotentiometer`, `AdiLed` + 3-Wire Expander `NewExt*` (`adi.h`, `ext_adi.h`) |
| `pros/brain.oc` | `Battery`, `Competition`, `UsdInstalled`, `UsdListFiles`, `Lcd` with button callbacks (`misc.h`, `llemu.h`) |
| `pros/screen.oc` | `Screen`, `TouchStatus`, `TouchEvent`, `TextFormat`, `TouchCallback` (`screen.h`) |
| `pros/device.oc` | `DeviceType`, `PluggedType` (`device.h`) |
| `pros/colors.oc` | `Rgb`, `ColorR`/`G`/`B`, and PROS `Color*` constants (`colors.h`) |
| `pros/rtos.oc` | `Delay`, `Millis`, `Micros`, `Timer`, `Task`, `Mutex`, `RecursiveMutex`, notifications (`rtos.h`) |
| `pros/shims.c` | ARM C shims for aggregate sensor ABI (HFA) and PROS 4.2.2 workarounds |
| `lvgl/` | `Obj`, `Color`, `Event`, `Timer`, `Font`, layouts, styles, and widgets for PROS `liblvgl` (LVGL 9.2) |
| `example/robot.oc` | A sample robot exporting PROS entry points with an LVGL autonomous selector GUI |

## Conventions

- Commands return `bool` (true when PROS reports success).
- Getters return PROS's raw values. On failure that is `pros.ErrInt` (PROS_ERR) or
  `pros.ErrFloat` (PROS_ERR_F); check with `pros.IsErr` / `pros.IsErrFloat`.
- PROS C enums map to Ocean enums, which convert to the C value internally.
- ADI ports take `1`–`8` or `'A'`–`'H'`.
- Use pointer receivers for types that hold state: `MotorGroup`, `AdiDigitalOut`,
  `Timer`. Ocean copies struct values, so `g := group; g.Add(m)` does not change `group`.

## Requirements

Requires **Ocean v0.6.0** or newer (prefix type syntax `*T`/`[]T`/`buffer<T, N>`,
`@pack` structs, passing and returning C-compatible structs and unions by value,
`const` pointers, and C function pointers via `&extern.name` for callbacks).

## Using it in a PROS project

Ocean has no V5 target: the brain is a 32-bit ARM Cortex-A9, and Ocean builds for
x86_64, aarch64, riscv64 and wasm. To get around this, have Ocean emit LLVM IR, then
compile that IR for the Cortex-A9 with Clang. PROS's own Makefile links the
resulting object together with the PROS kernel.

You need:

- The [PROS CLI](https://pros.cs.purdue.edu/v5/getting-started/) and its
  `arm-none-eabi` toolchain.
- `ocean` and Clang with the ARM backend (`clang --print-targets | grep arm`).
- A checkout of the Ocean compiler, for the runtime source
  `compiler/runtime/core.c`. Use the commit your `ocean` was built from, or
  `main` if they match.
- This repository.

### 1. Create the PROS project

```sh
pros conductor new-project my-robot
cd my-robot
rm src/main.cpp   # Ocean provides initialize/opcontrol/...; keeping both is a duplicate-symbol error
```

### 2. Add the Ocean robot package

Put your robot code in an `ocean/` directory inside the project.
`example/robot.oc` is a good starting point:

```sh
mkdir ocean
cp /path/to/ocean-v5/example/robot.oc ocean/
```

Create `ocean/ocean.mod`. Point `replace` at your copy of this repository; a
relative path is resolved from the directory that holds `ocean.mod`:

```text
module robot

ocean 0.1

require github.com/junglehornet/ocean-v5 v0.0.0
replace github.com/junglehornet/ocean-v5 => ../../ocean-v5
```

The package must export the PROS entry points with `extern func`. It doesn't need
`func main`:

```ocean
extern func initialize() { setup(); }
extern func disabled() {}
extern func competition_initialize() {}
extern func autonomous() { runAutonomous(); }
extern func opcontrol() { runOpcontrol(); }
```

Check it on your computer with `ocean check ocean`. Don't add `*_test.oc` files to
this package: testing links a host executable, and the PROS functions don't exist
there.

### 3. Add the Ocean build to the PROS Makefile

The project's `Makefile` ends with `-include ./common.mk`. Add the variables
**above** that line, so `common.mk` sees the extra objects in `ELF_DEPS`:

```make
# ---- Ocean ----------------------------------------------------------------
OCEAN         ?= ocean
OCEAN_CLANG   ?= clang
OCEAN_DIR     := $(ROOT)/ocean
OCEAN_V5      ?= $(ROOT)/../ocean-v5
OCEAN_RUNTIME ?= $(HOME)/ocean/compiler/runtime/core.c
# Recursive (=), so it copies the CPU, FPU, float ABI and Thumb flags from
# common.mk's MFLAGS when the rule runs.
OCEAN_ARCH     = --target=armv7a-none-eabi $(filter -mcpu=% -mfpu=% -mfloat-abi=% -mthumb,$(MFLAGS))
ELF_DEPS      += $(BINDIR)/ocean.o $(BINDIR)/ocean_shims.o $(BINDIR)/ocean_runtime.o
```

Add the rules **below** the `-include ./common.mk` line, so they don't become the
default goal. Recipe lines must start with a tab:

```make
# ---- Ocean ----------------------------------------------------------------
OCEAN_SOURCES := $(shell find $(OCEAN_DIR) $(OCEAN_V5)/pros $(OCEAN_V5)/lvgl -name '*.oc' ! -name '*_test.oc')

# 1. Ocean -> LLVM IR. Emit for wasm32, then remove its target lines.
$(BINDIR)/ocean.ll: $(OCEAN_SOURCES) $(OCEAN_DIR)/ocean.mod
	@mkdir -p $(BINDIR)
	OCOS=js OCARCH=wasm $(OCEAN) build --emit-llvm $(OCEAN_DIR) -o $(BINDIR)/ocean.wasm.ll
	sed -E '/^target (datalayout|triple) =/d' $(BINDIR)/ocean.wasm.ll > $@

# 2. LLVM IR -> Cortex-A9 object, with the same float ABI and sections as PROS.
$(BINDIR)/ocean.o: $(BINDIR)/ocean.ll
	$(OCEAN_CLANG) $(OCEAN_ARCH) -Os -ffunction-sections -fdata-sections \
		-funwind-tables -fno-pic -Wno-override-module -c -x ir $< -o $@

# 3. ARM C shims (aggregate sensor ABI and PROS 4.2.2 workarounds), built with PROS's GCC.
$(BINDIR)/ocean_shims.o: $(OCEAN_V5)/pros/shims.c
	@mkdir -p $(BINDIR)
	$(CC) -c $(MFLAGS) $(INCLUDE) $(CPPFLAGS) $(GCCFLAGS) -o $@ $<

# 4. The Ocean runtime (allocation, arrays, panics), built with PROS's GCC and newlib.
$(BINDIR)/ocean_runtime.o: $(OCEAN_RUNTIME)
	@mkdir -p $(BINDIR)
	$(CC) -c $(MFLAGS) $(CPPFLAGS) $(GCCFLAGS) -w -DOC_LIBRARY -D__thread= -D_longjmp=longjmp -o $@ $<
```

Then build and upload as usual:

```sh
pros make        # or: make
pros upload      # or: pros mu (make + upload)
```

You can override the paths on the command line, for example
`make OCEAN_V5=~/src/ocean-v5 OCEAN_RUNTIME=~/src/ocean/compiler/runtime/core.c`.
`make clean` removes the Ocean outputs together with the rest of `bin/`.

### Why the build is set up this way

- **Why wasm32 IR, not the host's IR?** For the host, Ocean embeds its runtime in
  the IR as x86-64 (or AArch64) assembly, which Clang can't compile for ARM. IR for a
  target other than the host doesn't contain the runtime. wasm32 also has 32-bit
  pointers and 8-byte-aligned `i64`/`f64`, the same as the ARM EABI. Removing the
  `target datalayout`/`target triple` lines lets Clang apply the Cortex-A9's
  settings.
- **`OCEAN_ARCH` copies `-mcpu`, `-mfpu`, `-mfloat-abi` and `-mthumb` from
  `MFLAGS`** in your project's `common.mk`, so the object matches however your
  PROS version compiles. PROS 4.2 uses `-mfloat-abi=hard -mthumb`; older templates
  use `softfp`. If the float ABI differs, the linker rejects the object, or
  `double` arguments arrive in the wrong registers. Check with
  `llvm-readobj --arch-specific bin/ocean.o`: `ABI_VFP_args` should say
  `AAPCS VFP` for hard-float.
- **`-ffunction-sections -fdata-sections`** let PROS's `--gc-sections` link drop
  unused wrappers. **`-funwind-tables`** matches PROS; the `__aeabi_unwind_cpp_pr*`
  references it produces are satisfied by libgcc.
- **`-DOC_LIBRARY`** leaves out the runtime's executable startup code (`oc_start`),
  which expects a `main` package. PROS provides the program's entry point instead.
  `ocean build` passes the same flag when it builds a library.
- **`-D_longjmp=longjmp`**: newlib has no `_longjmp`. The runtime only reaches it
  while unwinding to a `recover()`, which this build doesn't support anyway.
- **`-D__thread=`** makes the runtime's thread-local variables (`oc_top`,
  `oc_in_defer`, …) ordinary globals. Bare-metal newlib has no thread pointer for
  `__thread`. This makes the next rule necessary.
- **Ocean code may only run in one PROS task.** The competition callbacks run one
  at a time, so they're fine. Don't start a second task that calls Ocean, and
  don't call Ocean from C++ code running in another task. A C++ task (a GUI, for
  example) should talk to Ocean through plain C functions that Ocean calls, as
  [gladosv4](../gladosv4) does with its screen GUI.
- The runtime only needs `malloc`/`free`, `write`, `getenv`, `atexit` and `setjmp`
  from libc, all of which newlib in PROS provides.
- Ocean's global initializers (such as the example's `bot`) run from a
  `.init_array` constructor (`oc_init_globals`). PROS runs constructors for C++
  globals in user code, so it should run this one before `initialize`, but that
  hasn't been checked on a brain yet.

### What works and what doesn't

This pipeline has been tested end to end on [gladosv4](../gladosv4), a full
competition program with a C++ screen GUI:

- `make` builds and links `bin/monolith.bin` with Arch's `arm-none-eabi-gcc` 16.2
  and newlib (`pacman -S arm-none-eabi-gcc arm-none-eabi-newlib`).
- In the [vex-v5-qemu](https://github.com/vexide/vex-v5-qemu) simulator, PROS 4.2.2
  boots and calls the Ocean `initialize`. The GUI that `initialize` starts
  draws on the brain screen.
- Breakpoints in GDB show the Ocean code sending the expected arguments:
  - The global initializers produced the right signed ports.
  - `initialize` configures each motor's cartridge.
  - `opcontrol` runs its 10 ms loop.
  - With injected joystick values, the drive math produces exactly the RPMs the
    original C++ formulas predict. That covers `math.Pow`, `math.Round`, and
    hard-float `double` arguments.

**Not yet tested:** a real brain. The simulator stubs every device (motors read as
unplugged and the controller reads as idle), so physical behaviour still needs a
robot.

These limits follow from how the object is built:

- **Same rules as WebAssembly.** Because the IR is emitted for wasm, `recover()`
  traps instead of recovering. The `threads` and `sync` packages can't be imported.
  `io.Print*` has no output path: its native assembly is skipped. Use the
  controller, `pros.Lcd`, `pros.Screen`, or `lvgl` for output.
- **No runtime-expanded C variadic calls** (such as `...any` spread into an
  extern). Fixed-argument variadic calls work without libffi.

## API reference

Everything below is in package `pros` (`import "github.com/junglehornet/ocean-v5/pros";`). The library
exports exactly these names.

Unless a description says otherwise:

- **Commands** return `bool`: `true` when PROS reports success. When a call fails,
  PROS sets `errno`; this library doesn't expose it yet.
- **Integer getters** return `pros.ErrInt` on failure. **Float getters** return
  `pros.ErrFloat`.
- **Smart ports** are `1`–`21`. **ADI ports** are `1`–`8`, `'a'`–`'h'` or `'A'`–`'H'`.
- Device structs only store a port number or handle, so they're cheap to copy and pass
  by value. The exceptions are `MotorGroup`, `AdiDigitalOut`/`Pneumatic`, `AdiLed` and `Timer`:
  their methods have pointer receivers. Keep those in a variable or field and call
  methods on it, not on a copy.

### Errors

| Name | Type | Description |
| --- | --- | --- |
| `ErrInt` | `int` | `PROS_ERR` (`2147483647`), returned by integer getters on failure. |
| `ErrFloat` | `float` | `PROS_ERR_F` (+infinity), returned by float getters on failure. |
| `IsErr(value int) bool` | func | `value == ErrInt`. |
| `IsErrFloat(value float) bool` | func | `value == ErrFloat`. |

```ocean
pos := arm.Position();
if (pros.IsErrFloat(pos)) { /* motor unplugged or wrong port */ }
```

### Timing, tasks, and synchronization (`rtos.oc`)

#### Constants and types

| Name | Type | Description |
| --- | --- | --- |
| `TaskFn` | `extern func(*void) void` | C task entry point (`extern func myTask(param *void)`). |
| `TaskPriorityMax` / `Min` / `Default` | `const int` | `16`, `1`, `8`. |
| `TaskStackDepthDefault` / `Min` | `const int` | `0x2000`, `0x200` (words). |
| `TimeoutMax` | `const u32` | `0xFFFFFFFF` (wait indefinitely). |

#### Enums

| Enum | Variants |
| --- | --- |
| `TaskState` | `Running`, `Ready`, `Blocked`, `Suspended`, `Deleted`, `Invalid` |
| `NotifyAction` | `None`, `Bits`, `Incr`, `Overwrite`, `NoOverwrite` |

#### Timing functions

| Function | Returns | Description |
| --- | --- | --- |
| `Millis()` | `int` | Milliseconds since PROS started. |
| `Micros()` | `int` | Microseconds since PROS started. |
| `Delay(ms int)` | — | Block the current task for `ms` milliseconds (lets other tasks run). |
| `NewTimer()` | `Timer` | A `Timer` that starts now. |

#### `Timer`

Runs a loop at a fixed period. The period doesn't drift with how long the loop body
takes, because it wraps `task_delay_until`.

| Method | Description |
| --- | --- |
| `(t *Timer) Wait(ms int)` | Block until `ms` milliseconds after the previous `Wait` (or `NewTimer`). |

```ocean
timer := pros.NewTimer();
for (;;) {
    // ... read sensors, drive motors ...
    timer.Wait(10);   // 100 Hz
}
```

#### `Task`

> Remember that Ocean code itself may only run in one PROS task (see [Why the build is set up this way](#why-the-build-is-set-up-this-way)).

| Function | Returns | Description |
| --- | --- | --- |
| `CreateTask(fn TaskFn, param *void, name string)` | `Task` | Start a new task with default priority and stack depth. |
| `CreateTaskWith(fn TaskFn, param *void, prio, stackDepth int, name string)` | `Task` | Start a new task with explicit priority and stack depth (words). |
| `CurrentTask()` | `Task` | Handle to the currently running task. |
| `TaskByName(name string)` | `Task` | Look up a task by name; check `IsValid()`. |
| `TaskCount()` | `int` | Number of tasks managed by the kernel. |
| `TaskNotifyTake(clearOnExit bool, timeout u32)` | `u32` | Wait for the calling task's notification value to become nonzero. |

| Method | Returns | Description |
| --- | --- | --- |
| `IsValid()` | `bool` | Handle is non-null. |
| `Delete()` | — | Delete the task. |
| `Priority()` / `SetPriority(prio int)` | `int` / — | Read or change task priority. |
| `State()` | `TaskState` | Current FreeRTOS task state. |
| `Suspend()` / `Resume()` | — | Suspend or resume the task. |
| `Join()` | — | Wait until the task finishes (routed through `ocean_task_join`, so unrelated caller notifications do not complete it early). |
| `Name()` | `string` | Task name. |
| `Notify()` | `bool` | Increment the task's notification value. |
| `NotifyExt(value u32, action NotifyAction)` | `(u32, u32)` | Send a notification action; returns `(status, previousValue)`. |
| `NotifyClear()` | `bool` | Clear the task's pending notification state. |

#### `Mutex` and `RecursiveMutex`

| Function | Returns | Description |
| --- | --- | --- |
| `NewMutex()` | `Mutex` | Create a FreeRTOS mutex. |
| `NewRecursiveMutex()` | `RecursiveMutex` | Create a recursive FreeRTOS mutex. |

| Method (both types) | Returns | Description |
| --- | --- | --- |
| `IsValid()` | `bool` | Handle is non-null. |
| `Take(timeout u32)` | `bool` | Lock the mutex, waiting up to `timeout` ms (`TimeoutMax` for forever). |
| `Give()` | `bool` | Unlock the mutex. |
| `Delete()` | — | Delete the mutex. |

### Motors (`motor.oc`)

#### Enums

| Enum | Variants | Notes |
| --- | --- | --- |
| `BrakeMode` | `Coast`, `Brake`, `Hold` | What a motor does when stopped. `Coast` spins freely, `Brake` shorts the windings, `Hold` actively holds position. |
| `Gearset` | `Red`, `Green`, `Blue` | Cartridge: 36:1 / 100 RPM, 18:1 / 200 RPM, 6:1 / 600 RPM. |
| `EncoderUnits` | `Degrees`, `Rotations`, `Counts` | Units for positions. `Counts` are raw encoder ticks and depend on the cartridge. |

| Method | Returns | Description |
| --- | --- | --- |
| `(g Gearset) MaxRPM()` | `int` | 100, 200 or 600. |

#### Constructors

| Function | Description |
| --- | --- |
| `NewMotor(port int) Motor` | The motor on `port`. A negative port (`-1`…`-21`) runs it reversed, as in PROS 4. Doesn't change any motor settings. |
| `NewMotorWith(port int, gearset Gearset, brake BrakeMode) Motor` | `NewMotor`, then sets the cartridge and brake mode. |

#### `Motor`: movement

| Method | Returns | Description |
| --- | --- | --- |
| `Move(value int)` | `bool` | Open-loop output from `-127` to `127`, the same scale as a joystick. |
| `MoveVoltage(millivolts int)` | `bool` | Open-loop output from `-12000` to `12000` mV. |
| `MoveVelocity(rpm int)` | `bool` | Built-in velocity controller. Limited to the cartridge's `MaxRPM`. |
| `MoveAbsolute(position float, rpm int)` | `bool` | Profiled move to `position` (in the motor's encoder units) at up to `rpm`. Returns immediately. |
| `MoveRelative(position float, rpm int)` | `bool` | Profiled move by `position` units, measured from the current **target**. Returns immediately. |
| `ModifyProfiledVelocity(rpm int)` | `bool` | Change the speed of a running `MoveAbsolute`/`MoveRelative`. |
| `Brake()` | `bool` | Stop using the motor's `BrakeMode`. |
| `Stop()` | `bool` | Same as `Move(0)`. |

#### `Motor`: telemetry

| Method | Returns | Unit / description |
| --- | --- | --- |
| `Port()` | `int` | The signed port the motor was created with. |
| `Position()` | `float` | Current position in the motor's encoder units. |
| `TargetPosition()` | `float` | Target of the last profiled move. |
| `Velocity()` | `float` | Measured RPM. |
| `TargetVelocity()` | `int` | Commanded RPM. |
| `CurrentDraw()` | `int` | mA. |
| `Voltage()` | `int` | mV. |
| `Power()` | `float` | W. |
| `Torque()` | `float` | N·m. |
| `Temperature()` | `float` | °C. |
| `Efficiency()` | `float` | Percent, `0`–`100`. |
| `Direction()` | `int` | `1` forward, `-1` reverse. |
| `IsOverCurrent()` | `bool` | Current limit reached. |
| `IsOverTemp()` | `bool` | Temperature limit reached. |
| `Faults()` | `int` | `motor_fault_e_t` bit mask: `0x01` over temperature, `0x02` driver fault, `0x04` over current, `0x08` driver over current. |
| `Flags()` | `int` | `motor_flag_e_t` bit mask: `0x01` busy, `0x02` zero velocity, `0x04` zero position. |

#### `Motor`: configuration

| Method | Returns | Description |
| --- | --- | --- |
| `TarePosition()` | `bool` | Make the current position read `0`. |
| `SetZeroPosition(position float)` | `bool` | Make the current position read `position`. |
| `SetBrakeMode(mode BrakeMode)` / `BrakeMode()` | `bool` / `BrakeMode` | Set or read the brake mode. |
| `SetGearing(gearset Gearset)` / `Gearing()` | `bool` / `Gearset` | Set or read the cartridge. Set it to match the installed cartridge, or velocities and positions will be wrong. `Gearing()` returns `Green` if the motor can't be read. |
| `MaxRPM()` | `int` | The configured cartridge's free speed (100, 200 or 600), or `0` if the gearing can't be read. Use it to scale percentages to RPM. |
| `SetEncoderUnits(units EncoderUnits)` / `EncoderUnits()` | `bool` / `EncoderUnits` | Set or read the position units. |
| `SetCurrentLimit(milliamps int)` / `CurrentLimit()` | `bool` / `int` | Default 2500 mA. |
| `SetVoltageLimit(millivolts int)` / `VoltageLimit()` | `bool` / `int` | mV. |
| `SetReversed(reversed bool)` / `IsReversed()` | `bool` / `bool` | Software reversal, applied **in addition to** a negative port. |

```ocean
lift := pros.NewMotorWith(8, pros.Gearset.Red, pros.BrakeMode.Hold);
lift.TarePosition();
lift.MoveAbsolute(720.0, 100);          // two turns, in degrees
```

### Motor groups (`motor_group.oc`)

A `MotorGroup` sends every command to all of its motors, such as one side of a
drivetrain. PROS's C API has no motor groups, so this type is implemented in Ocean.

| Function | Description |
| --- | --- |
| `NewMotorGroup(ports ...int) MotorGroup` | One `Motor` per port. Negative ports are reversed. |

All methods have pointer receivers (`g *MotorGroup`). A command method sends the
command to **every** motor. It returns `true` only if all of them succeeded.

| Method | Returns | Description |
| --- | --- | --- |
| `Add(motor Motor)` | — | Append a motor. |
| `Len()` | `int` | Number of motors. |
| `At(i int)` | `Motor` | The `i`th motor (bounds-checked), for per-motor telemetry. |
| `Move(value int)` | `bool` | As `Motor.Move`. |
| `MoveVoltage(millivolts int)` | `bool` | As `Motor.MoveVoltage`. |
| `MoveVelocity(rpm int)` | `bool` | As `Motor.MoveVelocity`. |
| `MoveAbsolute(position float, rpm int)` | `bool` | As `Motor.MoveAbsolute`. |
| `MoveRelative(position float, rpm int)` | `bool` | As `Motor.MoveRelative`. |
| `Brake()` | `bool` | As `Motor.Brake`. |
| `Stop()` | `bool` | `Move(0)`. |
| `TarePosition()` | `bool` | As `Motor.TarePosition`. |
| `SetBrakeMode(mode BrakeMode)` | `bool` | |
| `SetGearing(gearset Gearset)` | `bool` | |
| `SetEncoderUnits(units EncoderUnits)` | `bool` | |
| `SetCurrentLimit(milliamps int)` | `bool` | |
| `Position()` | `float` | Average over the motors that respond. `ErrFloat` if none respond. |
| `Velocity()` | `float` | Average RPM over the motors that respond. `ErrFloat` if none respond. |
| `Temperature()` | `float` | The **hottest** motor, °C. `ErrFloat` if none respond. |

```ocean
left := pros.NewMotorGroup(-1, -2, -3);
left.SetGearing(pros.Gearset.Blue);
left.Move(master.Analog(pros.Analog.LeftY));
```

### Controller (`controller.oc`)

| Enum | Variants |
| --- | --- |
| `Analog` | `LeftX`, `LeftY`, `RightX`, `RightY` |
| `Button` | `L1`, `L2`, `R1`, `R2`, `Up`, `Down`, `Left`, `Right`, `X`, `B`, `Y`, `A` |

| Function | Description |
| --- | --- |
| `Master() Controller` | The primary controller. |
| `Partner() Controller` | The second controller. |

| Method | Returns | Description |
| --- | --- | --- |
| `IsConnected()` | `bool` | Controller is paired and connected. |
| `Analog(axis Analog)` | `int` | Joystick axis, `-127` to `127`. |
| `Pressed(button Button)` | `bool` | Button is currently held. |
| `NewPress(button Button)` | `bool` | `true` once per press, until the button is released. PROS tracks this **per task**, so always call it from the same task. |
| `BatteryCapacity()` | `int` | Controller battery capacity, as reported by PROS. |
| `BatteryLevel()` | `int` | Controller battery level, as reported by PROS. |
| `SetText(line, col int, text string)` | `bool` | Write `text` at line `0`–`2`, column `0`–`14`. The controller accepts one screen update every 50 ms; faster writes are dropped. |
| `ClearLine(line int)` | `bool` | Clear one line. |
| `Clear()` | `bool` | Clear the screen. |
| `Rumble(pattern string)` | `bool` | Vibrate: `.` short, `-` long, ` ` pause, up to 8 characters, e.g. `"..-"`. |

```ocean
master := pros.Master();
if (master.NewPress(pros.Button.A)) clamp.Toggle();
master.SetText(0, 0, "Auton: left");
```

### Inertial sensor (`imu.oc`)

#### Structs and enums

On failure, all `f64` fields in IMU structs are `ErrFloat`.

| Type | Fields / Variants | Description |
| --- | --- | --- |
| `ImuQuaternion` | `X, Y, Z, W f64` | Unit quaternion (`quaternion_s_t`). |
| `ImuEuler` | `Pitch, Roll, Yaw f64` | Euler angles in degrees (`euler_s_t`). |
| `ImuGyro` | `X, Y, Z f64` | Angular velocity in degrees/s (`imu_gyro_s_t`). |
| `ImuAccel` | `X, Y, Z f64` | Acceleration in g (`imu_accel_s_t`). |
| `ImuOrientation` | `ZUp`, `ZDown`, `XUp`, `XDown`, `YUp`, `YDown`, `Error` | Physical mounting orientation (`imu_orientation_e_t`). |

| Function | Description |
| --- | --- |
| `NewImu(port int) Imu` | The IMU on `port`. Doesn't start calibration. |

| Method | Returns | Description |
| --- | --- | --- |
| `Port()` | `int` | Smart port. |
| `Reset()` | `bool` | Start calibration (about 2 s) and return immediately. Keep the robot still. |
| `ResetBlocking()` | `bool` | Calibrate and wait until calibration finishes. |
| `IsCalibrating()` | `bool` | Calibration still running. Returns `false` on error. |
| `Status()` | `int` | Raw `imu_status_e_t`: `0x01` calibrating, `0xFF` error. |
| `SetDataRate(ms int)` | `bool` | Sample period. Minimum 5 ms, in multiples of 5. |
| `Rotation()` | `float` | Total rotation in degrees, unbounded, clockwise positive. |
| `Heading()` | `float` | Rotation wrapped to `[0, 360)`. |
| `Quaternion()` | `ImuQuaternion` | Orientation as a unit quaternion. |
| `Euler()` | `ImuEuler` | Pitch, roll, and yaw in degrees. |
| `GyroRate()` | `ImuGyro` | Raw gyroscope angular velocity in degrees/s. |
| `Accel()` | `ImuAccel` | Raw accelerometer reading in g. |
| `PhysicalOrientation()` | `ImuOrientation` | Physical mounting orientation. |
| `Pitch()` / `Roll()` / `Yaw()` | `float` | Euler angles in degrees. |
| `Tare()` | `bool` | Zero heading, rotation, pitch, roll and yaw. |
| `TareEuler()` | `bool` | Zero pitch, roll and yaw. |
| `TareHeading()` / `TareRotation()` / `TarePitch()` / `TareRoll()` / `TareYaw()` | `bool` | Zero one value. |
| `SetEuler(target ImuEuler)` | `bool` | Set pitch, roll and yaw simultaneously. |
| `SetHeading(degrees float)` / `SetRotation(…)` / `SetPitch(…)` / `SetRoll(…)` / `SetYaw(…)` | `bool` | Make one value read `degrees`. |

```ocean
imu := pros.NewImu(10);
imu.ResetBlocking();
imu.SetHeading(90.0);   // robot starts facing 90°
```

### Rotation, distance and optical sensors (`sensors.oc`)

#### `Rotation`

| Function | Description |
| --- | --- |
| `NewRotation(port int) Rotation` | The rotation sensor on `port`. |
| `NewRotationReversed(port int) Rotation` | Same, then `SetReversed(true)`. |

| Method | Returns | Description |
| --- | --- | --- |
| `Port()` | `int` | Smart port. |
| `Position()` | `int` | Total rotation in centidegrees (1/100°), unbounded. |
| `Angle()` | `int` | Absolute angle in centidegrees, `0`–`35999`. |
| `Velocity()` | `int` | Centidegrees per second. |
| `ResetPosition()` | `bool` | Make `Position()` read `0`. |
| `SetPosition(centidegrees int)` | `bool` | Make `Position()` read `centidegrees`. |
| `Reset()` | `bool` | Set `Position()` to the current absolute `Angle()`. |
| `SetDataRate(ms int)` | `bool` | Sample period. Minimum 5 ms. |
| `SetReversed(reversed bool)` | `bool` | Set the counting direction. |
| `Reverse()` | `bool` | Flip the counting direction. |
| `IsReversed()` | `bool` | Current counting direction. |

#### `Distance`

| Function | Description |
| --- | --- |
| `NewDistance(port int) Distance` | The distance sensor on `port`. |

| Method | Returns | Description |
| --- | --- | --- |
| `Port()` | `int` | Smart port. |
| `Get()` | `int` | Distance in mm. `9999` when nothing is detected. |
| `Confidence()` | `int` | `0`–`63`. Only meaningful beyond about 200 mm. |
| `ObjectSize()` | `int` | Relative size estimate, `0`–`400`. |
| `ObjectVelocity()` | `float` | m/s relative to the sensor. |

#### `Optical`

| Type | Fields / Variants | Description |
| --- | --- | --- |
| `OpticalDirection` | `NoGesture`, `Up`, `Down`, `Right`, `Left`, `Error` | Detected gesture direction (`optical_direction_e_t`). |
| `OpticalRgb` | `Red, Green, Blue, Brightness f64` | Processed RGB and brightness (`optical_rgb_s_t`). |
| `OpticalRaw` | `Clear, Red, Green, Blue u32` | Raw unprocessed RGBC channels (`optical_raw_s_t`). |
| `OpticalGesture` | `Up, Down, Left, Right, Type, Pad u8; Count u16; Time u32` | Raw gesture detection data (`optical_gesture_s_t`). |

| Function | Description |
| --- | --- |
| `NewOptical(port int) Optical` | The optical sensor on `port`. |

| Method | Returns | Description |
| --- | --- | --- |
| `Port()` | `int` | Smart port. |
| `Hue()` | `float` | `0`–`359.999` degrees. |
| `Saturation()` | `float` | `0`–`1`. |
| `Brightness()` | `float` | `0`–`1`. |
| `Proximity()` | `int` | `0` (far) to `255` (close). |
| `SetLed(percent int)` / `Led()` | `bool` / `int` | White LED brightness, `0`–`100`. |
| `Rgb()` | `OpticalRgb` | Processed RGB and brightness values. |
| `Raw()` | `OpticalRaw` | Raw unprocessed RGBC channel values. |
| `Gesture()` | `OpticalDirection` | Most recent detected gesture direction. |
| `GestureRaw()` | `OpticalGesture` | Most recent raw gesture data. |
| `EnableGesture()` / `DisableGesture()` | `bool` | Turn gesture detection on or off. Read gestures with `Gesture()` and `GestureRaw()`. |
| `SetIntegrationTime(ms float)` / `IntegrationTime()` | `bool` / `float` | Sample time, `3`–`712` ms. |

```ocean
optical := pros.NewOptical(12);
optical.SetLed(100);
isRed := optical.Hue() < 20 || optical.Hue() > 340;
```

### Three-wire (ADI) ports and 3-Wire Expander (`adi.oc`)

Constructors configure the port's mode, so create each ADI device once, during
`initialize`. Every device also has a `NewExt*` constructor whose first parameter
is the 3-Wire Expander's smart port (`1`–`21`); `InternalAdiPort` (`22`) is the
brain's built-in ADI port ID.

#### Enums

| Enum | Variants |
| --- | --- |
| `AdiPortConfig` | `AnalogIn`, `AnalogOut`, `DigitalIn`, `DigitalOut`, `LegacyGyro`, `LegacyServo`, `LegacyPwm`, `LegacyEncoder`, `LegacyUltrasonic`, `Undefined`, `Error` |
| `AdiPotentiometerType` | `Edr` (0–250°), `V2` (0–333°) |

#### `AdiPort`

Raw access to any ADI port on the brain or an expander.

| Function | Description |
| --- | --- |
| `NewAdiPort(port int) AdiPort` | Raw ADI port handle on the brain. |
| `NewExtAdiPort(expanderPort, port int) AdiPort` | Raw ADI port handle on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `Config()` / `SetConfig(config AdiPortConfig)` | `AdiPortConfig` / `bool` | Read or set port mode. |
| `Value()` / `SetValue(value int)` | `int` / `bool` | Read or write raw port value. |

#### `AdiDigitalOut` and `Pneumatic`

A digital output, such as a solenoid or an LED. `Pneumatic` is an alias for
`AdiDigitalOut`. The struct remembers its last state, so its methods have pointer
receivers.

| Function | Description |
| --- | --- |
| `NewAdiDigitalOut(port int, initial bool) AdiDigitalOut` | Configure `port` as an output and write `initial`. |
| `NewExtAdiDigitalOut(expanderPort, port int, initial bool) AdiDigitalOut` | Same on a 3-Wire Expander. |
| `NewPneumatic(port int, extended bool) Pneumatic` | Same, using solenoid naming. |
| `NewExtPneumatic(expanderPort, port int, extended bool) Pneumatic` | Same on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `(o *AdiDigitalOut) Set(value bool)` | `bool` | Write the output. |
| `(o *AdiDigitalOut) Toggle()` | `bool` | Invert the output. Returns the **new state**, not a success flag. |
| `(o *AdiDigitalOut) State()` | `bool` | Last value written. |

#### `AdiDigitalIn`

A digital input, such as a bumper or limit switch.

| Function | Description |
| --- | --- |
| `NewAdiDigitalIn(port int) AdiDigitalIn` | Configure `port` as a digital input. |
| `NewExtAdiDigitalIn(expanderPort, port int) AdiDigitalIn` | Same on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `Get()` | `bool` | Input is high (pressed). |
| `NewPress()` | `bool` | `true` once per press. PROS tracks this per task. |

#### `AdiAnalogIn`

An analog input, such as a potentiometer, line sensor or light sensor.

| Function | Description |
| --- | --- |
| `NewAdiAnalogIn(port int) AdiAnalogIn` | Configure `port` as an analog input. |
| `NewExtAdiAnalogIn(expanderPort, port int) AdiAnalogIn` | Same on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `Get()` | `int` | Raw 12-bit reading, `0`–`4095`. |
| `Calibrate()` | `int` | Average the input over about 500 ms and store that as the baseline. Returns the baseline. Blocks. |
| `Calibrated()` | `int` | `Get()` minus the baseline. |
| `CalibratedHR()` | `int` | 16-bit calibrated reading, for integrating rate sensors. |

#### `AdiMotor`

A legacy 393 motor (through a Motor Controller 29) or a servo.

| Function | Description |
| --- | --- |
| `NewAdiMotor(port int) AdiMotor` | Configure `port` for PWM output. |
| `NewExtAdiMotor(expanderPort, port int) AdiMotor` | Same on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `Set(speed int)` | `bool` | `-127` to `127`. Out-of-range values are clamped. |
| `Get()` | `int` | Last speed set. |
| `Stop()` | `bool` | Set to `0`. |

#### `AdiEncoder`

A legacy quadrature encoder.

| Function | Description |
| --- | --- |
| `NewAdiEncoder(top, bottom int, reversed bool) AdiEncoder` | Encoder on two adjacent ports. `top` must be an odd port (`A`, `C`, `E`, `G`). |
| `NewExtAdiEncoder(expanderPort, top, bottom int, reversed bool) AdiEncoder` | Same on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `Get()` | `int` | Ticks. 360 per revolution. |
| `Reset()` | `bool` | Make `Get()` read `0`. |
| `Shutdown()` | `bool` | Release both ports. |

#### `AdiUltrasonic`

A legacy ultrasonic rangefinder.

| Function | Description |
| --- | --- |
| `NewAdiUltrasonic(ping, echo int) AdiUltrasonic` | `ping` (the output) must be an odd port; `echo` is the port after it. |
| `NewExtAdiUltrasonic(expanderPort, ping, echo int) AdiUltrasonic` | Same on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `Get()` | `int` | Distance in cm. `0` when nothing is in range. |
| `Shutdown()` | `bool` | Release both ports. |

#### `AdiGyro`

A legacy yaw-rate gyroscope.

| Function | Description |
| --- | --- |
| `NewAdiGyro(port int, multiplier float) AdiGyro` | Initialize a gyro (starts a ~1300 ms calibration if not yet configured). |
| `NewExtAdiGyro(expanderPort, port int, multiplier float) AdiGyro` | Same on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `Get()` | `float` | Angle in tenths of a degree (`3600` per revolution when `multiplier == 1`). |
| `Reset()` | `bool` | Zero the heading. |
| `Shutdown()` | `bool` | Release the port. |

#### `AdiPotentiometer`

A legacy VEX EDR or V2 potentiometer.

| Function | Description |
| --- | --- |
| `NewAdiPotentiometer(port int, potType AdiPotentiometerType) AdiPotentiometer` | Initialize a potentiometer (`Edr` or `V2`). |
| `NewExtAdiPotentiometer(expanderPort, port int, potType AdiPotentiometerType) AdiPotentiometer` | Same on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `Angle()` | `float` | Angle in degrees (`0`–`250` for EDR, `0`–`333` for V2). |

#### `AdiLed`

Drives a WS2812B addressable LED strip. Methods take pointer receivers (`*AdiLed`).

| Function | Description |
| --- | --- |
| `NewAdiLed(port, length int) AdiLed` | Initialize an LED strip of `length` pixels. |
| `NewExtAdiLed(expanderPort, port, length int) AdiLed` | Same on a 3-Wire Expander. |

| Method | Returns | Description |
| --- | --- | --- |
| `(l *AdiLed) Len()` | `int` | Number of pixels. |
| `(l *AdiLed) Update()` | `bool` | Send the current pixel buffer to the strip. |
| `(l *AdiLed) SetAll(color u32)` | `bool` | Fill all pixels with `0x00RRGGBB` and update. |
| `(l *AdiLed) SetPixel(index int, color u32)` | `bool` | Set pixel `index` (0-based) and update. |
| `(l *AdiLed) ClearAll()` | `bool` | Turn off all pixels. |
| `(l *AdiLed) ClearPixel(index int)` | `bool` | Turn off pixel `index` (0-based). |

```ocean
clamp := pros.NewPneumatic('A', false);
limit := pros.NewAdiDigitalIn('B');
if (limit.Get()) clamp.Set(true);
```

### Brain: battery, competition and screen (`brain.oc`)

These types have no fields and no constructors. Declare a zero value and call its
methods:

```ocean
battery: pros.Battery;
field: pros.Competition;
lcd: pros.Lcd;
```

#### `Battery`

| Method | Returns | Unit / description |
| --- | --- | --- |
| `Capacity()` | `float` | Percent remaining. |
| `Current()` | `int` | mA. |
| `Temperature()` | `float` | °C. |
| `Voltage()` | `int` | mV. |

#### `Competition`

| Method | Returns | Description |
| --- | --- | --- |
| `Status()` | `int` | Raw bit mask: `0x01` disabled, `0x02` autonomous, `0x04` connected to field control. |
| `IsDisabled()` | `bool` | Robot is disabled. |
| `IsAutonomous()` | `bool` | In the autonomous period. |
| `IsConnected()` | `bool` | Connected to a competition switch or field control. |

#### microSD card

| Function | Returns | Description |
| --- | --- | --- |
| `UsdInstalled()` | `bool` | Report whether a microSD card is inserted in the V5 brain. |
| `UsdListFiles(path string, maxBytes int)` | `string` | Newline-separated directory listing on the microSD card (use `"/"` for root, without `"/usd/"`). Returns `""` on failure. |

#### `Lcd`

The PROS legacy LCD emulator (llemu) on the brain screen. It needs the `liblvgl`
template in the PROS project.

| Type | Definition | Description |
| --- | --- | --- |
| `LcdCallback` | `extern func() void` | C callback for LLEMU button presses (`&extern.myHandler`). |
| `LcdTextAlign` | `Left`, `Center`, `Right` | Horizontal text alignment for LLEMU lines. |

| Method | Returns | Description |
| --- | --- | --- |
| `Initialize()` | `bool` | Start the emulator. Call it once before the other methods. |
| `IsInitialized()` | `bool` | Emulator is running. |
| `Shutdown()` | `bool` | Stop the emulator. |
| `SetText(line int, text string)` | `bool` | Write `text` on line `0`–`7`. |
| `SetTextAlign(alignment LcdTextAlign)` | — | Set horizontal text alignment. |
| `ClearLine(line int)` | `bool` | Clear one line. |
| `Clear()` | `bool` | Clear all lines. |
| `ReadButtons()` | `int` | 3-bit button mask (`4` left, `2` center, `1` right). |
| `LeftPressed()` / `CenterPressed()` / `RightPressed()` | `bool` | Whether each LLEMU button is pressed. |
| `RegisterLeftCallback(cb LcdCallback)` / `RegisterCenterCallback(cb)` / `RegisterRightCallback(cb)` | `bool` | Register a C callback for each LLEMU button. |

```ocean
lcd: pros.Lcd;
lcd.Initialize();
battery: pros.Battery;
lcd.SetText(0, "Battery OK");
if (battery.Capacity() < 30) lcd.SetText(0, "Battery LOW");
```


### GPS sensor (`gps.oc`)

On failure, all `f64` fields in GPS structs are `ErrFloat`.

| Type | Fields | Description |
| --- | --- | --- |
| `GpsPosition` | `X, Y f64` | Field coordinates or mounting offset in meters (`gps_position_s_t`). |
| `GpsStatus` | `X, Y, Pitch, Roll, Yaw f64` | Combined position (m) and orientation (deg) (`gps_status_s_t`). |
| `GpsOrientation` | `Pitch, Roll, Yaw f64` | Orientation in degrees (`gps_orientation_s_t`). |
| `GpsGyro` | `X, Y, Z f64` | Angular velocity in degrees/s (`gps_gyro_s_t`). |
| `GpsAccel` | `X, Y, Z f64` | Acceleration in g (`gps_accel_s_t`). |

| Function | Description |
| --- | --- |
| `NewGps(port int) Gps` | The GPS sensor on smart port `1`–`21`. |
| `NewGpsWith(port int, xInitial, yInitial, headingInitial, xOffset, yOffset float) Gps` | `NewGps`, then calls `InitializeFull`. |

| Method | Returns | Description |
| --- | --- | --- |
| `Port()` | `int` | Smart port. |
| `InitializeFull(xInitial, yInitial, headingInitial, xOffset, yOffset float)` | `bool` | Set initial field pose (m, deg) and sensor offset from turning center (m). |
| `SetOffset(xOffset, yOffset float)` / `Offset()` | `bool` / `GpsPosition` | Set or read sensor mounting offset in meters. |
| `SetPosition(xInitial, yInitial, headingInitial float)` | `bool` | Set initial field coordinates (m) and heading (deg). |
| `SetDataRate(ms int)` | `bool` | Refresh period in ms (minimum 5). |
| `Error()` | `float` | Estimated RMS position error in meters. |
| `Status()` | `GpsStatus` | Combined position and orientation. |
| `Position()` | `GpsPosition` | X and Y field coordinates in meters. |
| `PositionX()` / `PositionY()` | `float` | Individual X or Y coordinate in meters. |
| `Orientation()` | `GpsOrientation` | Pitch, roll, and yaw in degrees. |
| `Pitch()` / `Roll()` / `Yaw()` | `float` | Individual orientation angles in degrees. |
| `Heading()` / `HeadingRaw()` | `float` | Heading in `[0, 360)` or unbounded degrees clockwise from north. |
| `GyroRate()` | `GpsGyro` | Raw gyroscope angular velocity in degrees/s. |
| `GyroRateX()` / `GyroRateY()` / `GyroRateZ()` | `float` | Individual gyroscope axis in degrees/s. |
| `Accel()` | `GpsAccel` | Raw accelerometer reading in g. |
| `AccelX()` / `AccelY()` / `AccelZ()` | `float` | Individual accelerometer axis in g. |

### Vision sensor (`vision.oc`)

#### Constants, types, and helpers

| Name | Type / Definition | Description |
| --- | --- | --- |
| `VisionFovWidth` / `VisionFovHeight` | `const int` | `316`, `212` pixels. |
| `VisionObjectErrSig` | `const u16` | `255` (sentinel signature on error). |
| `VisionColorCode` | `type = u16` | Color code combining 2–5 signature IDs. |
| `VisionObjectType` | `Normal`, `ColorCode`, `Line` | Detected object kind (`vision_object_type_e_t`). |
| `VisionZero` | `TopLeft`, `Center` | Coordinate origin (`vision_zero_e_t`). |
| `VisionSignature` | `Id u8; Range f32; UMin, UMax, UMean, VMin, VMax, VMean i32; Rgb, Type u32` | Color signature (`vision_signature_s_t`). |
| `VisionObject` | `Signature u16; Type u8; LeftCoord, TopCoord, Width, Height i16; Angle u16; XMiddleCoord, YMiddleCoord i16` | Detected object (`vision_object_s_t`). Methods: `ObjectType() VisionObjectType`, `IsError() bool`. |

| Function | Returns | Description |
| --- | --- | --- |
| `NewVision(port int)` | `Vision` | Vision sensor on smart port `1`–`21`. |
| `VisionSignatureFromUtility(id, uMin, uMax, uMean, vMin, vMax, vMean int, rangeVal float, kind int)` | `VisionSignature` | Construct a signature from Vision Utility parameters. |
| `PrintVisionSignature(sig VisionSignature)` | `bool` | Print a signature as a C initializer list to stdout. |

| Method | Returns | Description |
| --- | --- | --- |
| `Port()` | `int` | Smart port. |
| `ObjectCount()` | `int` | Number of objects currently detected. |
| `GetBySize(sizeId int)` | `VisionObject` | `sizeId`-th largest detected object (`0` = largest). |
| `GetBySig(sizeId, sigId int)` | `VisionObject` | `sizeId`-th largest object matching signature `sigId` (`1`–`7`). |
| `GetByCode(sizeId int, code VisionColorCode)` | `VisionObject` | `sizeId`-th largest object matching `code`. |
| `ReadBySize(sizeId, count int)` | `[]VisionObject` | Read up to `count` (capped at 255) objects starting at `sizeId`. |
| `ReadBySig(sizeId, sigId, count int)` | `[]VisionObject` | Read up to `count` (capped at 255) objects matching `sigId` starting at zero-based match offset `sizeId`. |
| `ReadByCode(sizeId int, code VisionColorCode, count int)` | `[]VisionObject` | Read up to `count` (capped at 255) objects matching `code` starting at zero-based match offset `sizeId`. |
| `CreateColorCode(sig1, sig2, sig3, sig4, sig5 int)` | `VisionColorCode` | Combine 2–5 signature IDs (pass `0` for unused slots). |
| `Signature(signatureId int)` / `SetSignature(signatureId int, sig VisionSignature)` | `VisionSignature` / `bool` | Read or store a color signature (`1`–`7`). |
| `Exposure()` / `SetExposure(percent int)` | `int` / `bool` | Read or set exposure (`0`–`150`). |
| `WhiteBalance()` / `SetWhiteBalance(rgb u32)` | `int` / `bool` | Read or set manual white balance RGB. |
| `SetAutoWhiteBalance(enabled bool)` | `bool` | Enable or disable automatic white balance. |
| `SetLed(rgb u32)` / `ClearLed()` | `bool` | Override the sensor LED color or restore automatic mode. |
| `SetZeroPoint(zero VisionZero)` | `bool` | Set coordinate origin (`TopLeft` or `Center`). |
| `SetWifiMode(enabled bool)` | `bool` | Enable or disable sensor Wi-Fi mode. |

### AI Vision sensor (`ai_vision.oc`)

#### Constants, enums, and structs

| Name | Type / Fields | Description |
| --- | --- | --- |
| `AiVisionMaxObjectCount` / `AiVisionMaxClassnameCount` | `const int` | `24`, `20`. |
| `AiVisionModeTags` / `Colors` / `Objects` / `ColorMerge` / `All` | `const u8` | Detection mode bit flags (`1`, `2`, `4`, `16`, `7`). |
| `AiVisionDetectedColor` / `Code` / `Object` / `Tag` | `const u8` | `AiVisionObject.Type` tags (`1`, `2`, `4`, `8`). |
| `AiVisionTagFamily` | `Circle21h7`, `Tag16h5`, `Tag25h9`, `Tag61h11` | AprilTag family (`aivision_tag_family_e_t`). |
| `AiVisionColor` | `Id, Red, Green, Blue u8; HueRange, SaturationRange f32` | Color signature (`aivision_color_s_t`). |
| `AiVisionCode` | `Id, Length u8; C1, C2, C3, C4, C5 i16` | Color code (`aivision_code_s_t`). |
| `AiVisionObjectColor` | `XOffset, YOffset, Width, Height, Angle u16` | Color/code detection payload. |
| `AiVisionObjectTag` | `X0, Y0, X1, Y1, X2, Y2, X3, Y3 i16` | AprilTag four-corner payload. |
| `AiVisionObjectElement` | `XOffset, YOffset, Width, Height, Score u16` | AI model element payload. |
| `AiVisionObjectData` | `union { Color AiVisionObjectColor; Tag AiVisionObjectTag; Element AiVisionObjectElement }` | Payload union of `AiVisionObject`. |
| `AiVisionObject` | `Id, Type u8; Object AiVisionObjectData` | Detected object (`aivision_object_s_t`); inspect `Type` against `AiVisionDetected*`. |

| Function | Description |
| --- | --- |
| `NewAiVision(port int) AiVision` | AI Vision sensor on smart port `1`–`21`. |

| Method | Returns | Description |
| --- | --- | --- |
| `Port()` | `int` | Smart port. |
| `Reset()` | `bool` | Reset sensor configuration. |
| `EnabledDetectionTypes()` | `int` | Bit mask of enabled `AiVisionMode*` detection types. |
| `SetEnabledDetectionTypes(bits, bitmask u8)` | `bool` | Update enabled detection modes under `bitmask`. |
| `EnableDetectionTypes(typesMask u8)` / `DisableDetectionTypes(typesMask u8)` | `bool` | Enable or disable specific `AiVisionMode*` flags. |
| `SetTagFamily(family AiVisionTagFamily)` / `SetTagFamilyOverride(family AiVisionTagFamily)` | `bool` | Select AprilTag family (or override). |
| `SetColor(color AiVisionColor)` / `Color(id int)` | `bool` / `AiVisionColor` | Configure or read a color signature. |
| `SetCode(code AiVisionCode)` / `Code(id int)` | `bool` / `AiVisionCode` | Configure or read a color code. |
| `ObjectCount()` | `int` | Number of currently detected objects. |
| `Object(index int)` | `AiVisionObject` | Detected object at `index`. |
| `Objects()` | `[]AiVisionObject` | All currently detected objects (up to `AiVisionMaxObjectCount`). |
| `ClassNameCount()` | `int` | Number of AI model class names reported by the sensor. |
| `ClassName(id int)` | `string` | Class name string for class ID `0`–`19`. |
| `StartAwb()` | `bool` | Run automatic white balance calibration. |
| `SetUsbBoundingBoxOverlay(enabled bool)` | `bool` | Toggle USB video bounding-box overlay. |
| `Temperature()` | `float` | Sensor temperature in °C. |

### VEXlink radio (`link.oc`)

| Name | Type / Variants | Description |
| --- | --- | --- |
| `LinkBufferSize` | `const int` | `512` bytes. |
| `LinkType` | `Receiver`, `Transmitter` | VEXlink role (`link_type_e_t`). |

| Function | Description |
| --- | --- |
| `NewLink(port int, linkId string, kind LinkType) Link` | Initialize a VEXlink radio on smart port `1`–`21`. |
| `NewLinkOverride(port int, linkId string, kind LinkType) Link` | Same, overriding the controller radio. |

| Method | Returns | Description |
| --- | --- | --- |
| `Port()` | `int` | Smart port. |
| `Connected()` | `bool` | Radio link is connected. |
| `RawReceivableSize()` | `int` | Bytes available to read, or `ErrInt`. |
| `RawTransmittableSize()` | `int` | Free bytes in the transmit buffer, or `ErrInt`. |
| `TransmitRaw(data []u8)` | `int` | Send raw bytes; returns bytes sent or `ErrInt`. |
| `ReceiveRaw(maxBytes int)` | `[]u8` | Read up to `maxBytes` raw bytes. |
| `Transmit(data []u8)` | `int` | Send a packeted message (start byte + length + checksum); returns bytes sent or `ErrInt`. |
| `ReceiveExact(size int)` | `[]u8` | Read a packeted message of **exactly** `size` bytes (`1`–`65535`). A size mismatch flushes the receive buffer and returns empty. |
| `ClearReceiveBuf()` | `bool` | Clear the receive buffer. |

### Generic Serial (`serial.oc`)

RS-485 UART serial on a V5 smart port (`1`–`21`).

| Function | Description |
| --- | --- |
| `NewSerial(port, baudrate int) Serial` | Enable generic serial on `port` and set `baudrate`. |
| `NewSerialRaw(port int) Serial` | Return a `Serial` handle without calling `Enable` or `SetBaudrate`. |

| Method | Returns | Description |
| --- | --- | --- |
| `Port()` | `int` | Smart port. |
| `Enable()` | `bool` | Enable generic serial mode on the port. |
| `SetBaudrate(baudrate int)` | `bool` | Set UART baudrate. |
| `Flush()` | `bool` | Clear the input and output FIFOs. |
| `ReadAvail()` / `WriteFree()` | `int` | Available input bytes or free output bytes, or `ErrInt`. |
| `PeekByte()` / `ReadByte()` | `int` | Peek or read one byte (`-1` if empty, or `ErrInt`). |
| `Read(maxBytes int)` | `[]u8` | Read up to `maxBytes` currently available bytes without blocking. |
| `WriteByte(value u8)` | `int` | Write one byte; returns bytes written or `ErrInt`. |
| `Write(data []u8)` / `WriteString(text string)` | `int` | Write bytes or string; returns bytes written or `ErrInt`. |

### Brain Screen direct graphics and touch (`screen.oc`)

Zero-field struct (`scr: pros.Screen;`) wrapping PROS's direct brain screen API. For widget-based GUIs, use `lvgl` instead.

| Name | Type / Fields / Variants | Description |
| --- | --- | --- |
| `ScreenWidth` / `ScreenHeight` | `const int` | `480`, `240` pixels (usable area below the VEXos status bar). |
| `TouchCallback` | `extern func() void` | C callback for touchscreen events (`&extern.myHandler`). |
| `TextFormat` | `Small`, `Medium`, `Large`, `MediumCenter`, `LargeCenter` | Text size and alignment (`text_format_e_t`). |
| `TouchEvent` | `Released`, `Pressed`, `Held`, `Error` | Touchscreen event kind (`last_touch_e_t`). |
| `TouchStatus` | `Status u8; X, Y i16; PressCount, ReleaseCount i32` | Touchscreen state (`screen_touch_status_s_t`). Method: `Event() TouchEvent`. |

| Method | Returns | Description |
| --- | --- | --- |
| `SetPen(color u32)` / `Pen()` | `bool` / `u32` | Set or get foreground color (`0x00RRGGBB`). |
| `SetEraser(color u32)` / `Eraser()` | `bool` / `u32` | Set or get background/eraser color (`0x00RRGGBB`). |
| `Erase()` | `bool` | Fill the screen with the current eraser color. |
| `Scroll(startLine, lines int)` | `bool` | Scroll the screen starting at `startLine` by `lines`. |
| `ScrollArea(x0, y0, x1, y1, lines int)` | `bool` | Scroll a rectangular region by `lines`. |
| `CopyArea(x0, y0, x1, y1 int, pixels []u32, stride int)` | `bool` | Blit a pixel buffer to `[x0..x1] × [y0..y1]`; validates rectangle, `stride`, and slice length before calling PROS. |
| `DrawPixel(x, y int)` / `ErasePixel(x, y int)` | `bool` | Draw or erase a single pixel. |
| `DrawLine(x0, y0, x1, y1 int)` / `EraseLine(…)` | `bool` | Draw or erase a line. |
| `DrawRect(x0, y0, x1, y1 int)` / `EraseRect(…)` / `FillRect(…)` | `bool` | Outline, erase, or fill a rectangle. |
| `DrawCircle(x, y, radius int)` / `EraseCircle(…)` / `FillCircle(…)` | `bool` | Outline, erase, or fill a circle. |
| `Print(format TextFormat, line int, text string)` | `bool` | Draw literal `text` on 0-based `line` (routed through `ocean_screen_print`, safe with `%` and leak-free). |
| `PrintAt(format TextFormat, x, y int, text string)` | `bool` | Draw literal `text` at pixel `(x, y)` (routed through `ocean_screen_print_at`, safe with `%` and leak-free). |
| `Touch()` | `TouchStatus` | Read current touchscreen status. |
| `RegisterTouchCallback(cb TouchCallback, event TouchEvent)` | `bool` | Register a C callback for `Released`, `Pressed`, or `Held` (`Error` returns `false`). |

### Device inspection (`device.oc`)

| Name | Type / Variants | Description |
| --- | --- | --- |
| `DeviceType` | `None`, `Motor`, `Rotation`, `Imu`, `Distance`, `Radio`, `Vision`, `Adi`, `Optical`, `Gps`, `AiVision`, `Serial`, `Undefined` | Connected smart-port device kind (`v5_device_e_t`). |
| `PluggedType(port int)` | `func -> DeviceType` | Return the type of V5 device connected to smart port `1`–`21`. |

### Colors (`colors.oc`)

| Function | Returns | Description |
| --- | --- | --- |
| `Rgb(r, g, b int)` | `u32` | Pack 8-bit channels into `0x00RRGGBB`. |
| `ColorR(color u32)` / `ColorG(color u32)` / `ColorB(color u32)` | `int` | Extract an 8-bit channel (`0`–`255`). |

Also exports all 146 standard CSS/PROS 24-bit `u32` color constants from `pros/colors.h` (`ColorAliceBlue` through `ColorYellowGreen`, e.g. `ColorBlack`, `ColorWhite`, `ColorRed`, `ColorGreen`, `ColorBlue`, `ColorCyan`, `ColorDodgerBlue`, `ColorGold`, etc.).

## LVGL GUI library (`lvgl/`)

Import `github.com/junglehornet/ocean-v5/lvgl` to build touchscreen GUIs with PROS 4's bundled `liblvgl` (LVGL 9.2). Every widget is an `Obj` (`lv_obj_t*`), so positioning, layout, style, and event methods work uniformly on every widget.

### Core types, constants, screens, themes, and timers (`lvgl/lvgl.oc`)

#### Colors, geometry, and helpers

| Name | Type / Signature | Description |
| --- | --- | --- |
| `Color` | `struct { Blue, Green, Red u8 }` | `lv_color_t` (RGB888, passed by value). |
| `ColorHex(rgb u32)` | `func -> Color` | Build a `Color` from a `0xRRGGBB` value. |
| `ColorRgb(r, g, b int)` | `func -> Color` | Build a `Color` from `0`–`255` channels. |
| `ColorBlack()` / `White()` / `Red()` / `Green()` / `Blue()` / `Yellow()` / `Orange()` / `Cyan()` / `Purple()` / `Gray()` / `DarkGray()` | `func -> Color` | Convenience color constructors. |
| `Point` / `Area` | `struct { X, Y i32 }` / `struct { X1, Y1, X2, Y2 i32 }` | `lv_point_t` and `lv_area_t`. |
| `SizeContent` | `const int` | `LV_SIZE_CONTENT` (`0x3FFFFFFF`): wrap children. |
| `Pct(percent int)` | `func -> int` | Convert a percentage (`0`–`1000`) to an LVGL percentage coordinate. |

#### Constants

| Group | Constants |
| --- | --- |
| Opacity (`u8`) | `OpaTransp`, `Opa0`, `Opa10`, `Opa20`, `Opa30`, `Opa40`, `Opa50`, `Opa60`, `Opa70`, `Opa80`, `Opa90`, `Opa100`, `OpaCover` |
| Parts (`u32`, combine with states via `\|`) | `PartMain`, `PartScrollbar`, `PartIndicator`, `PartKnob`, `PartSelected`, `PartItems`, `PartCursor`, `PartAny` |
| States (`u32`) | `StateDefault`, `StateChecked`, `StateFocused`, `StateFocusKey`, `StateEdited`, `StateHovered`, `StatePressed`, `StateScrolled`, `StateDisabled`, `StateAny` |
| Flags (`u32`) | `FlagHidden`, `FlagClickable`, `FlagClickFocusable`, `FlagCheckable`, `FlagScrollable`, `FlagScrollElastic`, `FlagScrollMomentum`, `FlagScrollOne`, `FlagEventBubble`, `FlagIgnoreLayout`, `FlagFloating`, `FlagOverflowVisible`, `FlagFlexInNewTrack` |
| Directions (`u32`) | `DirNone`, `DirLeft`, `DirRight`, `DirTop`, `DirBottom`, `DirHor`, `DirVer`, `DirAll` |
| Border sides (`u32`) | `BorderSideNone`, `BorderSideBottom`, `BorderSideTop`, `BorderSideLeft`, `BorderSideRight`, `BorderSideFull`, `BorderSideInternal` |

#### Enums

| Enum | Variants |
| --- | --- |
| `Align` | `Default`, `TopLeft`, `TopMid`, `TopRight`, `BottomLeft`, `BottomMid`, `BottomRight`, `LeftMid`, `RightMid`, `Center`, `OutTopLeft`, `OutTopMid`, `OutTopRight`, `OutBottomLeft`, `OutBottomMid`, `OutBottomRight`, `OutLeftTop`, `OutLeftMid`, `OutLeftBottom`, `OutRightTop`, `OutRightMid`, `OutRightBottom` |
| `TextAlign` | `Auto`, `Left`, `Center`, `Right` |
| `GradDir` | `None`, `Ver`, `Hor` |
| `ScreenAnim` | `None`, `OverLeft`, `OverRight`, `OverTop`, `OverBottom`, `MoveLeft`, `MoveRight`, `MoveTop`, `MoveBottom`, `FadeIn`, `FadeOut`, `OutLeft`, `OutRight`, `OutTop`, `OutBottom` |
| `FlexFlow` | `Row`, `Column`, `RowWrap`, `RowReverse`, `RowWrapReverse`, `ColumnWrap`, `ColumnReverse`, `ColumnWrapReverse` |
| `FlexAlign` | `Start`, `End`, `Center`, `SpaceEvenly`, `SpaceAround`, `SpaceBetween` |

#### Screens, layers, themes, and fonts

| Function / Type | Returns | Description |
| --- | --- | --- |
| `ScreenActive()` | `Obj` | Currently displayed brain screen. |
| `NewScreen()` | `Obj` | Create a detached screen (`Obj` with no parent). |
| `ScreenLoad(scr Obj)` | — | Switch display to `scr`. |
| `ScreenLoadAnim(scr Obj, anim ScreenAnim, timeMs, delayMs int, autoDel bool)` | — | Switch to `scr` with an animation. |
| `LayerTop()` / `LayerSys()` / `LayerBottom()` | `Obj` | Overlay, system, and background layers. |
| `Font` | `struct` | Opaque `const lv_font_t*` handle. Method: `IsValid() bool`. |
| `ThemeFontSmall(obj Obj)` / `ThemeFontNormal(obj)` / `ThemeFontLarge(obj)` | `Font` | Active theme's small, normal, or large font. |
| `ThemeColorPrimary(obj Obj)` / `ThemeColorSecondary(obj)` | `Color` | Active theme's primary or secondary color. |

#### `Timer`

| Function / Type | Returns | Description |
| --- | --- | --- |
| `TimerCallback` | `extern func(*void) void` | Periodic C timer callback (`&extern.onTick`). |
| `CreateTimer(cb TimerCallback, periodMs int, userData *void)` | `Timer` | Create an LVGL timer running every `periodMs` ms. |

| Method | Returns | Description |
| --- | --- | --- |
| `IsValid()` | `bool` | Handle is non-null. |
| `Delete()` | — | Delete the timer. |
| `Pause()` / `Resume()` | — | Pause or resume the timer. |
| `SetPeriod(periodMs int)` | — | Change the period in ms. |
| `Ready()` / `Reset()` | — | Trigger on next tick or reset elapsed time. |
| `SetRepeatCount(count int)` | — | Number of remaining runs (`-1` for infinite). |
| `UserData()` | `*void` | Stored user-data pointer. |

### Objects, geometry, flags, states, and flex layout (`lvgl/obj.oc`)

| Function | Returns | Description |
| --- | --- | --- |
| `NewObj(parent Obj)` | `Obj` | Create a base container widget as a child of `parent`. |
| `ObjFromPtr(ptr *void)` | `Obj` | Wrap a raw `lv_obj_t*`. |

| Method | Returns | Description |
| --- | --- | --- |
| `IsValid()` / `Ptr()` | `bool` / `*void` | Check non-null or retrieve raw `lv_obj_t*`. |
| `Delete()` / `DeleteDelayed(delayMs int)` / `DeleteAsync()` | — | Delete object immediately, after delay, or asynchronously. |
| `Clean()` | — | Delete all children of the object. |
| `SetParent(parent Obj)` | — | Reparent the object. |
| `MoveToIndex(index int)` / `MoveForeground()` / `MoveBackground()` | — | Reorder within parent's child list. |
| `Screen()` / `Parent()` / `Child(index int)` / `ChildCount()` | `Obj` / `int` | Traverse the object hierarchy. |
| `SetPos(x, y int)` / `SetX(x int)` / `SetY(y int)` | — | Set position in pixels. |
| `SetSize(w, h int)` / `SetWidth(w int)` / `SetHeight(h int)` | — | Set size (pixels, `Pct(n)`, or `SizeContent`). |
| `SetContentWidth(w int)` / `SetContentHeight(h int)` | — | Set inner content area size. |
| `SetAlign(align Align)` / `Align(align Align, xOfs, yOfs int)` | — | Align within parent with optional offset. |
| `AlignTo(base Obj, align Align, xOfs, yOfs int)` | — | Align relative to another object `base`. |
| `Center()` | — | Center within parent. |
| `UpdateLayout()` | — | Recompute layout immediately. |
| `X()` / `Y()` / `Width()` / `Height()` | `int` | Read computed coordinates and dimensions. |
| `AddFlag(flag u32)` / `RemoveFlag(flag u32)` / `HasFlag(flag u32)` | — / `bool` | Manipulate or query `Flag*` bits. |
| `AddState(state u32)` / `RemoveState(state u32)` / `HasState(state u32)` | — / `bool` | Manipulate or query `State*` bits. |
| `SetHidden(bool)` / `IsHidden()` | — / `bool` | Toggle or query `FlagHidden`. |
| `SetChecked(bool)` / `IsChecked()` | — / `bool` | Toggle or query `StateChecked` (used by switches and checkboxes). |
| `SetDisabled(bool)` / `IsDisabled()` | — / `bool` | Toggle or query `StateDisabled`. |
| `SetUserData(data *void)` / `UserData()` | — / `*void` | Attach or read an arbitrary pointer. |
| `SetFlexFlow(flow FlexFlow)` | — | Enable flex layout with the given direction/wrapping. |
| `SetFlexAlign(mainPlace, crossPlace, trackPlace FlexAlign)` | — | Configure flex alignment along main, cross, and track axes. |
| `SetFlexGrow(grow int)` | — | Set flex grow factor on a flex child. |

### Local styles (`lvgl/style.oc`)

All style setters are methods on `Obj` taking a `selector u32` built from `Part* | State*` (e.g. `PartMain`, `PartMain | StatePressed`, `PartIndicator`).

| Category | Methods on `Obj` |
| --- | --- |
| Reset | `RemoveStyleAll()` |
| Background | `SetBgColor(color Color, sel)`, `SetBgOpa(opa u8, sel)`, `SetBgGradColor(color Color, sel)`, `SetBgGradDir(dir GradDir, sel)` |
| Border & outline | `SetBorderColor(Color, sel)`, `SetBorderOpa(u8, sel)`, `SetBorderWidth(int, sel)`, `SetBorderSide(u32, sel)`, `SetOutlineColor(Color, sel)`, `SetOutlineWidth(int, sel)`, `SetOutlineOpa(u8, sel)`, `SetOutlinePad(int, sel)` |
| Shadow, corners & opacity | `SetShadowColor(Color, sel)`, `SetShadowWidth(int, sel)`, `SetShadowOpa(u8, sel)`, `SetShadowOffset(x, y int, sel)`, `SetRadius(int, sel)`, `SetClipCorner(bool, sel)`, `SetOpa(u8, sel)` |
| Padding & margin | `SetPadTop/Bottom/Left/Right/Row/Column(int, sel)`, `SetPadAll/Hor/Ver(int, sel)`, `SetMarginTop/Bottom/Left/Right/All(int, sel)` |
| Text | `SetTextColor(Color, sel)`, `SetTextOpa(u8, sel)`, `SetTextFont(Font, sel)`, `SetTextAlign(TextAlign, sel)`, `SetTextLetterSpace(int, sel)`, `SetTextLineSpace(int, sel)` |
| Line & arc | `SetLineColor(Color, sel)`, `SetLineWidth(int, sel)`, `SetLineOpa(u8, sel)`, `SetLineRounded(bool, sel)`, `SetArcColor(Color, sel)`, `SetArcWidth(int, sel)`, `SetArcOpa(u8, sel)`, `SetArcRounded(bool, sel)` |
| Constraints & transforms | `SetMinWidth/MaxWidth/MinHeight/MaxHeight(int, sel)`, `SetTranslate(x, y int, sel)`, `SetTransformRotation(tenthsOfDeg int, sel)` |

### Events (`lvgl/event.oc`)

| Name | Type / Signature | Description |
| --- | --- | --- |
| `EventCallback` | `extern func(*void) void` | C callback receiving an `lv_event_t*`; wrap with `EventFromPtr(raw)`. |
| `EventFromPtr(raw *void)` | `func -> Event` | Wrap the raw pointer passed into an `EventCallback`. |
| `Event` methods | `Code() i32`, `Target() Obj`, `CurrentTarget() Obj`, `UserData() *void`, `Param() *void`, `StopBubbling()`, `StopProcessing()` | Inspect or control event propagation. |
| `Obj` event methods | `AddEventCb(cb EventCallback, filter i32, userData *void) *void`, `RemoveEventCb(cb EventCallback) bool`, `RemoveEventDsc(dsc *void) bool`, `SendEvent(code i32, param *void) bool` | Register, unregister, or dispatch events. |

Event code constants (`const i32`): `EventAll`, `EventPressed`, `EventPressing`, `EventPressLost`, `EventShortClicked`, `EventSingleClicked`, `EventDoubleClicked`, `EventTripleClicked`, `EventLongPressed`, `EventLongPressedRepeat`, `EventClicked`, `EventReleased`, `EventScrollBegin`, `EventScrollThrowBegin`, `EventScrollEnd`, `EventScroll`, `EventGesture`, `EventKey`, `EventRotary`, `EventFocused`, `EventDefocused`, `EventLeave`, `EventValueChanged`, `EventInsert`, `EventRefresh`, `EventReady`, `EventCancel`, `EventCreate`, `EventDelete`, `EventScreenUnloadStart`, `EventScreenLoadStart`, `EventScreenLoaded`, `EventScreenUnloaded`.

### Widgets (`lvgl/widgets.oc`)

| Widget | Constructor(s) | Methods on `Obj` & supporting types |
| --- | --- | --- |
| **Label** | `NewLabel(parent Obj, text string) Obj` | `SetText(string)`, `Text() string`, `SetLabelLongMode(LabelLongMode)` (`Wrap`, `Dot`, `Scroll`, `ScrollCircular`, `Clip`) |
| **Button** | `NewButton(parent Obj) Obj`, `NewLabeledButton(parent Obj, text string) (Obj, Obj)` | Returns `(button, label)` for `NewLabeledButton`. |
| **Bar** | `NewBar(parent Obj) Obj` | `BarSetValue(val int, anim bool)`, `BarSetStartValue(val int, anim bool)`, `BarSetRange(min, max int)`, `BarValue() int` |
| **Slider** | `NewSlider(parent Obj) Obj` | `SliderSetValue(val int, anim bool)`, `SliderSetRange(min, max int)`, `SliderValue() int`, `SliderIsDragged() bool` |
| **Arc** | `NewArc(parent Obj) Obj` | `ArcSetValue(int)`, `ArcSetRange(min, max int)`, `ArcSetAngles(start, end int)`, `ArcSetBgAngles(start, end int)`, `ArcSetRotation(deg int)`, `ArcValue() int` |
| **Switch** | `NewSwitch(parent Obj) Obj` | Read/set with `IsChecked()` / `SetChecked(bool)`. |
| **Checkbox** | `NewCheckbox(parent Obj, text string) Obj` | `CheckboxSetText(string)`, `CheckboxText() string`; read/set with `IsChecked()` / `SetChecked(bool)`. |
| **Dropdown** | `NewDropdown(parent Obj, options string) Obj` | `DropdownSetOptions(string)`, `DropdownAddOption(string, pos int)`, `DropdownClearOptions()`, `DropdownSetSelected(int)`, `DropdownSelected() int`, `DropdownSelectedText(maxBytes int) string` |
| **Roller** | `NewRoller(parent Obj, options string, infinite bool) Obj` | `RollerSetSelected(index int, anim bool)`, `RollerSetVisibleRowCount(int)`, `RollerSelected() int`, `RollerSelectedText(maxBytes int) string` |
| **Tabview** | `NewTabview(parent Obj) Obj` | `TabviewAddTab(string) Obj`, `TabviewRenameTab(index int, name string)`, `TabviewSetActive(index int, anim bool)`, `TabviewSetBarPosition(dir u32)`, `TabviewSetBarSize(int)`, `TabviewTabCount() int`, `TabviewActive() int`, `TabviewContent() Obj`, `TabviewTabBar() Obj` |
| **Chart** | `NewChart(parent Obj) Obj` | Types: `ChartType` (`None`, `Line`, `Bar`, `Scatter`), `ChartAxis` (`PrimaryY`, `SecondaryY`, `PrimaryX`, `SecondaryX`), `ChartSeries`. Methods: `ChartSetType(ChartType)`, `ChartSetPointCount(int)`, `ChartSetRange(ChartAxis, min, max int)`, `ChartSetDivLineCount(hdiv, vdiv int)`, `ChartAddSeries(Color, ChartAxis) ChartSeries`, `ChartSetNextValue(ChartSeries, int)`, `ChartSetAllValue(ChartSeries, int)`, `ChartRefresh()` |
| **LED** | `NewLed(parent Obj) Obj` | `LedSetColor(Color)`, `LedSetBrightness(int)`, `LedOn()`, `LedOff()`, `LedToggle()`, `LedBrightness() int` |
| **Spinner** | `NewSpinner(parent Obj, animTimeMs, arcAngle int) Obj` | — |
| **Table** | `NewTable(parent Obj) Obj` | `TableSetCellValue(row, col int, text string)`, `TableSetRowCount(int)`, `TableSetColumnCount(int)`, `TableSetColumnWidth(col, width int)` |
| **List** | `NewList(parent Obj) Obj` | `ListAddText(string) Obj`, `ListAddButton(string) Obj`, `ListButtonText(btn Obj) string` |
| **Textarea** | `NewTextarea(parent Obj) Obj` | `TextareaSetText(string)`, `TextareaAddText(string)`, `TextareaSetPlaceholder(string)`, `TextareaText() string`, `TextareaSetOneLine(bool)` |
| **Msgbox** | `NewMsgbox(parent Obj, title, text string) Obj` | `MsgboxAddFooterButton(string) Obj`, `MsgboxAddCloseButton() Obj`, `MsgboxClose()` |
