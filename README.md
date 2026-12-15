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
  by value. The exceptions are `MotorGroup`, `AdiDigitalOut`/`Pneumatic` and `Timer`:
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

### Timing (`rtos.oc`)

| Function | Description |
| --- | --- |
| `Millis() int` | Milliseconds since PROS started. |
| `Micros() int` | Microseconds since PROS started. |
| `Delay(ms int)` | Block the current task for `ms` milliseconds (lets other tasks run). |
| `NewTimer() Timer` | A `Timer` that starts now. |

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
| `Pitch()` / `Roll()` / `Yaw()` | `float` | Euler angles in degrees. |
| `Tare()` | `bool` | Zero heading, rotation, pitch, roll and yaw. |
| `TareEuler()` | `bool` | Zero pitch, roll and yaw. |
| `TareHeading()` / `TareRotation()` / `TarePitch()` / `TareRoll()` / `TareYaw()` | `bool` | Zero one value. |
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
| `EnableGesture()` / `DisableGesture()` | `bool` | Turn gesture detection on or off. Read gestures with `Gesture()` and `GestureRaw()`. |
| `SetIntegrationTime(ms float)` / `IntegrationTime()` | `bool` / `float` | Sample time, `3`–`712` ms. |

```ocean
optical := pros.NewOptical(12);
optical.SetLed(100);
isRed := optical.Hue() < 20 || optical.Hue() > 340;
```

### Three-wire (ADI) ports (`adi.oc`)

Constructors configure the port's mode, so create each ADI device once, during
`initialize`.

#### `AdiDigitalOut` and `Pneumatic`

A digital output, such as a solenoid or an LED. `Pneumatic` is an alias for
`AdiDigitalOut`. The struct remembers its last state, so its methods have pointer
receivers.

| Function | Description |
| --- | --- |
| `NewAdiDigitalOut(port int, initial bool) AdiDigitalOut` | Configure `port` as an output and write `initial`. |
| `NewPneumatic(port int, extended bool) Pneumatic` | Same, using solenoid naming. |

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

| Method | Returns | Description |
| --- | --- | --- |
| `Get()` | `bool` | Input is high (pressed). |
| `NewPress()` | `bool` | `true` once per press. PROS tracks this per task. |

#### `AdiAnalogIn`

An analog input, such as a potentiometer, line sensor or light sensor.

| Function | Description |
| --- | --- |
| `NewAdiAnalogIn(port int) AdiAnalogIn` | Configure `port` as an analog input. |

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

| Method | Returns | Description |
| --- | --- | --- |
| `Get()` | `int` | Distance in cm. `0` when nothing is in range. |
| `Shutdown()` | `bool` | Release both ports. |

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

#### `Lcd`

The PROS legacy LCD emulator (llemu) on the brain screen. It needs the `liblvgl`
template in the PROS project.

| Method | Returns | Description |
| --- | --- | --- |
| `Initialize()` | `bool` | Start the emulator. Call it once before the other methods. |
| `IsInitialized()` | `bool` | Emulator is running. |
| `Shutdown()` | `bool` | Stop the emulator. |
| `SetText(line int, text string)` | `bool` | Write `text` on line `0`–`7`. |
| `ClearLine(line int)` | `bool` | Clear one line. |
| `Clear()` | `bool` | Clear all lines. |

```ocean
lcd: pros.Lcd;
lcd.Initialize();
battery: pros.Battery;
lcd.SetText(0, "Battery OK");
if (battery.Capacity() < 30) lcd.SetText(0, "Battery LOW");
```


### Additional PROS 4 APIs

- **IMU struct readings (`imu.oc`)**: `Quaternion() ImuQuaternion`, `Euler() ImuEuler`, `GyroRate() ImuGyro`, `Accel() ImuAccel`, `SetEuler(ImuEuler) bool`, `PhysicalOrientation() ImuOrientation`.
- **Optical struct readings (`sensors.oc`)**: `Rgb() OpticalRgb`, `Raw() OpticalRaw`, `Gesture() OpticalDirection`, `GestureRaw() OpticalGesture`.
- **Device inspection (`device.oc`)**: `PluggedType(port int) DeviceType`.
- **Colors (`colors.oc`)**: `Rgb(r, g, b int) u32`, `ColorR`/`ColorG`/`ColorB`, and `Color*` constants (e.g. `ColorRed`, `ColorDodgerBlue`).
- **SD card & full LCD (`brain.oc`)**: `UsdInstalled() bool`, `UsdListFiles(path string, maxBytes int) string`; `Lcd.SetTextAlign(LcdTextAlign)`, `Lcd.ReadButtons()`, `Lcd.LeftPressed()`/`CenterPressed()`/`RightPressed()`, `Lcd.RegisterLeftCallback(LcdCallback)`/`Center`/`Right`.
- **GPS (`gps.oc`)**: `NewGps`, `NewGpsWith`, `InitializeFull`, `SetOffset`, `Offset() GpsPosition`, `SetPosition`, `SetDataRate`, `Error`, `Status() GpsStatus`, `Position() GpsPosition`, `PositionX`/`Y`, `Orientation() GpsOrientation`, `Pitch`/`Roll`/`Yaw`, `Heading`, `HeadingRaw`, `GyroRate() GpsGyro`, `Accel() GpsAccel`.
- **Vision (`vision.oc`)**: `NewVision`, `VisionSignatureFromUtility`, `CreateColorCode`, `GetBySize`/`GetBySig`/`GetByCode` returning `VisionObject`, `ReadBySize`/`ReadBySig`/`ReadByCode`, `ObjectCount`, `Signature`/`SetSignature`, `Exposure`/`SetExposure`, `WhiteBalance`/`SetWhiteBalance`, `SetAutoWhiteBalance`, `SetLed`/`ClearLed`, `SetZeroPoint`, `SetWifiMode`.
- **AI Vision (`ai_vision.oc`)**: `NewAiVision`, `Reset`, `EnableDetectionTypes`/`DisableDetectionTypes`/`SetEnabledDetectionTypes`, `SetTagFamily`/`SetTagFamilyOverride`, `SetColor`/`Color`, `SetCode`/`Code`, `ObjectCount`, `Object`/`Objects` returning `AiVisionObject` (tagged union of `Color`, `Tag`, `Element`), `ClassNameCount`/`ClassName`, `StartAwb`, `SetUsbBoundingBoxOverlay`, `Temperature`.
- **VEXlink (`link.oc`)**: `NewLink`, `NewLinkOverride`, `Connected`, `RawReceivableSize`, `RawTransmittableSize`, `TransmitRaw`/`ReceiveRaw`, `Transmit`/`ReceiveExact`, `ClearReceiveBuf`.
- **Generic Serial (`serial.oc`)**: `NewSerial`, `NewSerialRaw`, `Enable`, `SetBaudrate`, `Flush`, `ReadAvail`, `WriteFree`, `PeekByte`, `ReadByte`, `Read`, `WriteByte`, `Write`, `WriteString`.
- **ADI & 3-Wire Expander (`adi.oc`)**: `AdiPort`, `AdiGyro`, `AdiPotentiometer` (`AdiPotentiometerType.Edr`/`V2`), `AdiLed` (WS2812B strips), and `NewExt*` constructors for all ADI devices on a 3-Wire Expander smart port (`1`–`21`).
- **RTOS Tasks & Mutexes (`rtos.oc`)**: `CreateTask`/`CreateTaskWith` (taking `TaskFn = extern func(*void) void`), `CurrentTask`, `TaskByName`, `TaskCount`, `TaskNotifyTake`, `Task` methods (`Delete`, `Priority`, `SetPriority`, `State`, `Suspend`, `Resume`, `Name`, `Notify`, `NotifyExt`, `NotifyClear`, `Join`), `Mutex`, and `RecursiveMutex`.
- **Brain Screen direct graphics & touch (`screen.oc`)**: `Screen` (`SetPen`, `SetEraser`, `Pen`, `Eraser`, `Erase`, `Scroll`, `ScrollArea`, `CopyArea`, `DrawPixel`/`ErasePixel`, `DrawLine`/`EraseLine`, `DrawRect`/`EraseRect`/`FillRect`, `DrawCircle`/`EraseCircle`/`FillCircle`, `Print`, `PrintAt`, `Touch() TouchStatus`, `RegisterTouchCallback(TouchCallback, TouchEvent)`).

## LVGL GUI library (`lvgl/`)

Import `github.com/junglehornet/ocean-v5/lvgl` to build touchscreen GUIs with PROS 4's bundled `liblvgl` (LVGL 9.2).

- **Objects & screens (`lvgl/lvgl.oc`, `lvgl/obj.oc`)**: `ScreenActive`, `NewScreen`, `ScreenLoad`, `ScreenLoadAnim`, `LayerTop`/`Sys`/`Bottom`, `NewObj`, `Obj` positioning/sizing (`SetPos`, `SetSize`, `Align`, `AlignTo`, `Center`, `Pct`, `SizeContent`), flags/states (`AddFlag`, `RemoveFlag`, `SetHidden`, `SetChecked`, `SetDisabled`), flex layout (`SetFlexFlow`, `SetFlexAlign`, `SetFlexGrow`), theme fonts/colors, and `CreateTimer`.
- **Colors & styles (`lvgl/style.oc`)**: `Color` (`lv_color_t` passed by value), `ColorHex`, `ColorRgb`, named color helpers, `Part*`/`State*` selectors, and local style setters (`SetBgColor`, `SetBgOpa`, `SetBorderColor`, `SetBorderWidth`, `SetRadius`, `SetPadAll`/`Hor`/`Ver`/`Row`/`Column`, `SetTextColor`, `SetTextFont`, `SetTextAlign`, `SetShadow*`, `SetLine*`, `SetArc*`, etc.).
- **Events (`lvgl/event.oc`)**: `AddEventCb(&extern.handler, lvgl.EventClicked, userData)`, `EventFromPtr`, `Event.Code`, `Event.Target`, `Event.CurrentTarget`, `Event.UserData`, `SendEvent`.
- **Widgets (`lvgl/widgets.oc`)**: `NewLabel`, `NewButton`, `NewLabeledButton`, `NewBar`, `NewSlider`, `NewArc`, `NewSwitch`, `NewCheckbox`, `NewDropdown`, `NewRoller`, `NewTabview`, `NewChart` (`ChartSeries`), `NewLed`, `NewSpinner`, `NewTable`, `NewList`, `NewTextarea`, `NewMsgbox`.
