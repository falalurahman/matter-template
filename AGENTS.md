# AGENTS.md — working on this repo

Guide for people and coding agents (Claude Code, Codex, Cursor...). It covers
the layout, how to start a new Matter project from this template, and how to
build, test, flash and commission the firmware.

**Contents:** [Layout](#repository-layout) ·
[New project from this template](#start-a-new-matter-project-from-this-template) ·
[Prerequisites](#prerequisites) · [Build](#build) · [Test](#unit-tests) ·
[Flash and monitor](#flash-and-monitor) · [Commission](#commission-pair-the-device) ·
[Firmware architecture](#firmware-architecture) · [Adding an endpoint](#adding-a-new-endpoint) ·
[Configuration rules](#configuration-rules) · [Troubleshooting](#troubleshooting) ·
[Rules for agents](#rules-for-agents)

---

## Repository layout

```
.
├── firmware/                  PlatformIO project (ESP-IDF + Arduino as a component)
│   ├── platformio.ini         build targets: esp32, esp32c6, esp32h2, native (tests)
│   ├── CMakeLists.txt         ESP-IDF project file (CHIP_HAVE_CONFIG_H, per-target lockfiles)
│   ├── sdkconfig.defaults     ESP-IDF settings shared by all targets
│   ├── sdkconfig.defaults.*   per-chip settings (WiFi on esp32/esp32c6, Thread on esp32h2)
│   ├── dependencies.lock.*    pinned ESP-IDF component versions, one file per chip
│   ├── partitions.csv         4 MB flash layout (3 MB app)
│   ├── main/                  application: main.cpp, idf_component.yml (esp_matter)
│   ├── lib/MatterEndpoints/   Matter SDK wrappers: MatterInit, MatterLight
│   ├── lib/MatterLogic/       hardware-independent logic (host-testable): OnOffState
│   ├── scripts/               PlatformIO build hooks (restores shared managed components)
│   └── test/                  Unity unit tests, run on the host
├── hardware/                  PCB design (put the KiCad project in hardware/kicad/)
├── cad/                       enclosure / mechanical design files
├── AGENTS.md                  this file
└── CLAUDE.md                  pointer to this file for Claude Code
```

---

## Start a new Matter project from this template

1. **Copy the template without its git history.** Either use GitHub's
   **Use this template** button, or:

   ```bash
   git clone --depth 1 <template-repo-url> my-device
   cd my-device
   rm -rf .git
   git init -b main
   git add -A
   git commit -m "Start from matter-template"
   ```

   Make that first commit before building. The ESP Insights and RainMaker
   components run `git describe` during the build, and it fails in a
   repository with no commits.

2. **Rename the project and give it its own identity.**
   - `firmware/CMakeLists.txt`: `project(matter-template)` → `project(my-device)`.
   - `firmware/platformio.ini`: set the `MATTER_DEVICE_*` flags in
     `[esp32_common]`: product name and label, serial number, and a new
     **setup passcode** and **discriminator** (see
     [Commission](#commission-pair-the-device)). Every device on your network
     needs a different discriminator.
   - `README.md`: title and description.

3. **Pick your targets.** Delete the `[env:...]` sections in
   `firmware/platformio.ini` for chips you don't use, and update `default_envs`.
   Delete the matching `sdkconfig.defaults.<chip>` and `dependencies.lock.<chip>`.

4. **Replace the example endpoint.** Keep `MatterInit`. Replace or extend
   `MatterLight` with your device's endpoints (see
   [Adding a new endpoint](#adding-a-new-endpoint)), and put any logic that
   doesn't need the SDK in `lib/MatterLogic` with tests in `firmware/test/`.

5. **Build and test:**

   ```bash
   cd firmware
   pio test -e native
   pio run
   ```

6. **Commit and push** to a new GitHub repository.

---

## Prerequisites

- [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html)
  (`pio`), or VS Code with the PlatformIO IDE extension, which installs it. If
  `pio` isn't on your `PATH`, use `~/.platformio/penv/bin/pio`.
- A C++ compiler on the host for unit tests (`xcode-select --install` on macOS,
  `build-essential` on Debian/Ubuntu).
- ~5 GB of disk for the toolchains and Matter SDK, which PlatformIO downloads on
  the first build.
- For Thread (ESP32-H2): a Thread Border Router on your network (HomePod mini,
  Apple TV 4K, Google Nest Hub 2nd gen, a Home Assistant SkyConnect...).

All commands below run from `firmware/`.

---

## Build

```bash
pio run                 # all three firmware targets
pio run -e esp32h2      # one target: esp32 | esp32c6 | esp32h2
pio run -e esp32h2 -t clean
```

| Env       | Board                | Network | Commissioning |
|-----------|----------------------|---------|---------------|
| `esp32`   | `esp32dev`           | WiFi    | BLE           |
| `esp32c6` | `esp32-c6-devkitc-1` | WiFi    | BLE           |
| `esp32h2` | `esp32-h2-devkitm-1` | Thread  | BLE           |

The first build of each target takes several minutes, because it compiles the
whole ESP-IDF and Matter SDK. Later builds are incremental. A build uses most of
the machine's CPU and RAM: `pio run` builds the targets one after another, so
don't start other builds in parallel. Prefix with `nice -n 15` to keep the
machine responsive. The first build also needs network access, to download the
toolchains, the esp_matter component and the MatterDeviceProvider library.

If a build fails after you change `sdkconfig.defaults*`, `CMakeLists.txt` or the
platform version, delete that target's generated config and build cache and try
again:

```bash
rm -rf .pio/build/esp32h2 sdkconfig.esp32h2
pio run -e esp32h2
```

---

## Unit tests

```bash
pio test -e native
```

Always pass `-e native`. A plain `pio test` uses `default_envs` (the firmware
targets), which have no tests, so it runs nothing.

Tests run on your computer, not on a board. They cover `lib/MatterLogic`, the
code that doesn't depend on the Matter SDK or Arduino. Keep device logic there
(state machines, value conversion, thresholds, scheduling), so most of the
behaviour can be tested without hardware. `lib/MatterEndpoints` is only
compiled by the firmware builds.

- One folder per suite: `test/test_<name>/test_main.cpp`, using
  [Unity](https://docs.platformio.org/en/latest/advanced/unit-testing/frameworks/unity.html)
  assertions.
- Run one suite: `pio test -e native -f test_onoff_state`.
- Verbose output: `pio test -e native -v`.

---

## Flash and monitor

Connect the board over USB, then:

```bash
pio run -e esp32h2 -t upload              # build + flash
pio device monitor -e esp32h2             # serial monitor (Ctrl+C to quit)
pio run -e esp32h2 -t upload -t monitor   # both in one go
pio device list                           # list serial ports
```

- With several boards connected, choose the port with `--upload-port` and
  `--port`, e.g. `pio run -e esp32c6 -t upload --upload-port /dev/cu.usbmodem1101`.
- **Erase flash** (wipes Matter pairing data and WiFi/Thread credentials):
  `pio run -e esp32h2 -t erase`.
- If flashing can't connect, hold **BOOT**, tap **RESET**, release **BOOT**,
  then flash again.
- On the C6 and H2 dev kits, use the USB port that the monitor shows output on.
  This template enables USB CDC on those boards.

On boot the firmware turns the light on for one second, then off, and prints the
pairing codes if the device isn't paired yet.

---

## Commission (pair) the device

1. Flash and open the serial monitor. Look for:

   ```
   ──────── Matter pairing ────────
   Vendor              : DIY Matter (0xFFF1)
   Product             : Matter Template Light (0x8000)
   Serial number       : MT-0000-001
   Setup passcode      : 24681357
   Discriminator       : 2468
   Manual pairing code : 22343715062
   QR code payload     : MT:...
   QR code (open URL)  : https://project-chip.github.io/connectedhomeip/qrcode.html?data=MT%3A...
   ```

   If a `WARNING: the stack is not using the build-flag setup codes` line
   follows, the providers aren't in effect (see
   [Troubleshooting](#troubleshooting)).

2. In your Matter app (Apple Home, Google Home, Home Assistant...), add a
   Matter accessory and scan the QR code (open the URL on another screen) or
   type the manual pairing code. The phone uses BLE to hand over WiFi or Thread
   credentials.

3. Toggle the light in the app. `LIGHT_PIN` follows it, and the monitor prints
   `Light ON` / `Light OFF`.

4. To reset: hold **BOOT** for 5 seconds, which erases all Matter fabrics and
   reboots into pairing mode. Or run `pio run -e <env> -t erase`.

**Where the setup codes come from.** The
[MatterDeviceProvider](https://github.com/falalurahman/matter-device-provider)
library (in `lib_deps`, pinned to a tag) replaces the SDK's example providers
with ones built from the `MATTER_DEVICE_*` flags in `platformio.ini`. Its own
[AGENTS.md](https://github.com/falalurahman/matter-device-provider/blob/main/AGENTS.md)
documents every flag, the API and how to upgrade.

| Flag | Used for |
|---|---|
| `MATTER_DEVICE_SETUP_PASSCODE` | 8-digit setup code (1..99999998, not trivial values like `12345678`) |
| `MATTER_DEVICE_SETUP_DISCRIMINATOR` | 12-bit ID (0..4095) the phone uses to find this device; unique per device on your network |
| `MATTER_DEVICE_SERIAL_NUMBER` | Basic Information serial number; also seeds the SPAKE2+ salt and rotating device ID |
| `MATTER_DEVICE_VENDOR_NAME`, `MATTER_DEVICE_PRODUCT_NAME`, `MATTER_DEVICE_PRODUCT_LABEL` | Names shown in controller apps |
| `MATTER_DEVICE_VENDOR_ID`, `MATTER_DEVICE_PRODUCT_ID` | Keep `0xFFF1` / `0x8000` while using the test attestation certificate |

Invalid passcodes or discriminators fail the build with a `static_assert`.
The providers are registered through esp_matter's custom-provider hooks
(`CONFIG_CUSTOM_COMMISSIONABLE_DATA_PROVIDER`,
`CONFIG_CUSTOM_DEVICE_INSTANCE_INFO_PROVIDER`) by `MatterInit::start()`
**before** `esp_matter::start()`. Installing them after the stack has started
is too late, because the commissioning window is already open with the SDK's
test codes.

**Attestation is still a test certificate.** Controllers warn about an
"uncertified accessory", which is expected for DIY devices. For a product,
generate per-device credentials and certificates with
[esp-matter-mfg-tool](https://github.com/espressif/esp-matter-tools) and switch
to the factory data providers.

---

## Firmware architecture

```
main.cpp ──► MatterInit  (node lifecycle: init → endpoints → start, events)
         │      └─► MatterDeviceProvider  (library via lib_deps: identity + setup codes, pairing codes)
         └─► MatterLight (On/Off Light endpoint, device type 0x0100)
                └─► matter_logic::OnOffState  (pure C++, unit-tested)
```

- **Matter SDK directly, not Arduino's `Matter.h`.** The code uses
  `esp_matter::node` / `esp_matter::endpoint` and only reuses Arduino's
  `MatterEndPoint` base class. That keeps the binary smaller and leaves
  everything in esp_matter available (extra clusters, ICD/sleepy devices,
  custom events).
- **Startup order matters:** `MatterInit::init()` → every endpoint's `begin()`
  → `MatterInit::start()`. Endpoints can't be added after `start()`.
- **One path for state changes.** `MatterLight::setOnOff()` writes the Matter
  attribute. The SDK then calls `MatterInit::attrUpdateCB` →
  `MatterLight::attributeChangeCB` → `OnOffState::handleAttributeWrite()` →
  your `onChange` listener. Controller commands take the same path, so the
  hardware always matches the attribute.
- **Callbacks run on the Matter (CHIP) task**, not in `loop()`. Keep listeners
  short: set a pin, or set a flag for `loop()` to handle. Don't block or
  `delay()` in them.
- **Endpoint IDs** are given out in creation order: endpoint 0 is the root node,
  and the light is endpoint 1.

---

## Adding a new endpoint

Copy the `MatterLight` pattern:

1. Put the logic in `lib/MatterLogic/src/<Thing>State.h`, with no SDK includes,
   and test it in `test/test_<thing>/test_main.cpp`.
2. Add `lib/MatterEndpoints/src/Matter<Thing>.{h,cpp}`:
   - subclass `MatterEndPoint` and wrap both files in
     `#ifdef CONFIG_ESP_MATTER_ENABLE_DATA_MODEL`;
   - in `begin()`, create the endpoint with the matching
     `esp_matter::endpoint::<device_type>::create(node::get(), &cfg, ENDPOINT_FLAG_NONE, this)`.
     Passing `this` is what routes callbacks back to your object;
   - implement `attributeChangeCB()` and hand values to your logic class;
   - push values with `updateAttributeVal(ClusterId, AttributeId, &val)`.
3. Call `begin()` in `setup()` between `MatterInit::init()` and
   `MatterInit::start()`.
4. Run the tests and build every target.

The available device types (`on_off_light`, `temperature_sensor`,
`contact_sensor`, `on_off_plugin_unit`...) are in
`managed_components/espressif__esp_matter/components/esp_matter/esp_matter_endpoint.h`
after the first build. Working examples of sensor endpoints, a battery
`PowerSource` cluster and ICD (sleepy device) support are in the
`matter-plant-sensor` project.

---

## Configuration rules

- **ESP-IDF settings go in `sdkconfig.defaults` or `sdkconfig.defaults.<chip>`.**
  The generated `sdkconfig.<env>` files are gitignored and rebuilt from these.
  `pio run -e esp32h2 -t menuconfig` is fine for exploring, but copy any setting
  you keep into a defaults file.
- **Commit `dependencies.lock.<chip>`.** They pin the esp_matter and other
  ESP-IDF component versions, like a lockfile. `CMakeLists.txt` keeps one per
  chip (`idf_build_set_property(DEPENDENCIES_LOCK ...)`) so the targets don't
  overwrite each other's lock.
- **`managed_components/` is shared by all targets.** The component manager
  adds or removes components when you switch chips, and
  `scripts/ensure_managed_components.py` forces a CMake reconfigure when one of
  the current chip's components is missing or at a different version than its
  lockfile. Switching targets therefore adds a
  reconfigure (well under a minute), not a full rebuild.
- **MatterDeviceProvider is pinned to a tag** in `lib_deps`
  (`...matter-device-provider.git#v1.0.0`). To upgrade, change the tag and
  rebuild every target. To develop the library alongside this project, use
  `symlink://../../matter-device-provider` temporarily, and never commit it.
- **The platform version is pinned** in `[esp32_common]` in `platformio.ini`.
  To upgrade, change the version in the URL, delete `.pio/build` and the
  `sdkconfig.*` files, then rebuild and retest every target.
- Per-board pins and features are `-D` flags in each `[env:...]` section, e.g.
  `-D LIGHT_PIN=2`.

---

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `CHIP_DEVICE_CONFIG_MAX_DISCOVERED_IP_ADDRESSES was not declared` | `CHIP_HAVE_CONFIG_H` is missing from `firmware/CMakeLists.txt`. |
| `Source '.../https_server.crt.S' not found` | The `board_build.embed_txtfiles` certificate list is missing from `platformio.ini`. |
| `git-data/head-ref ... No such file or directory` | The git repository has no commits yet: commit once, then rebuild. |
| `UnknownBoard: Unknown board ID` | Board IDs have dashes: `esp32-c6-devkitc-1`, `esp32-h2-devkitm-1`. |
| Settings in `sdkconfig.defaults` have no effect | The old generated config wins: delete `sdkconfig.<env>` and `.pio/build/<env>`. |
| `pio test` runs 0 tests | Run `pio test -e native`. The firmware envs have no tests. |
| `Source 'managed_components/...' not found` | Building another chip removed a shared component or swapped in a different version of it. `scripts/ensure_managed_components.py` normally detects this (missing folder or `.component_hash` not matching the lockfile) and reconfigures; if not, `rm .pio/build/<env>/CMakeCache.txt` and rebuild. |
| H2 commissions but never comes online | No Thread Border Router, or it's on a different network from the phone. |
| `WARNING: the stack is not using the build-flag setup codes` | `CONFIG_CUSTOM_*_PROVIDER` missing from `sdkconfig.defaults` (delete `sdkconfig.<env>` after adding them), or `MatterDeviceProvider::install()` ran after `esp_matter::start()`. |
| Build fails with `MATTER_DEVICE_SETUP_PASSCODE must be ...` | The passcode or discriminator flag is out of range or a trivial value. |
| Controller can't find the device | The commissioning window closes after a while: reboot, or hold BOOT 5 s to reset. |

---

## Rules for agents

- Run `pio test -e native` and `pio run` (all targets) from `firmware/` before
  committing firmware changes, and report the results.
- Never commit generated or local files: `sdkconfig.<env>`, `.pio/`,
  `managed_components/`, `secrets.ini`, KiCad backups and caches. `.gitignore`
  covers them, so don't force-add anything.
- Keep SDK-independent logic in `lib/MatterLogic` with tests, and the SDK glue
  in `lib/MatterEndpoints`.
- Change ESP-IDF configuration only through `sdkconfig.defaults*`.
- Don't change the pinned platform version, the esp_matter version, the
  MatterDeviceProvider tag or the partition table unless asked to. Each affects
  every target.
- Run firmware builds one at a time. A Matter build uses most of the machine's
  CPU and RAM, so never start several in parallel.
- First builds are slow (several minutes per target), so run them in the
  background.
