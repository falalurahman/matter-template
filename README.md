# Matter template

Starting point for ESP32 Matter devices: firmware, PCB and enclosure in one
repository.

- **`firmware/`**: PlatformIO + ESP-IDF + Arduino firmware with a minimal Matter
  On/Off Light. Builds for ESP32 (WiFi), ESP32-C6 (WiFi) and ESP32-H2 (Thread),
  with BLE commissioning on all three and host-run unit tests.
- **`hardware/`**: PCB design (KiCad).
- **`cad/`**: enclosure and mechanical parts.

```bash
cd firmware
pio test -e native                        # unit tests on your computer
pio run                                   # build esp32, esp32c6, esp32h2
pio run -e esp32h2 -t upload -t monitor   # flash and watch the serial log
```

See [AGENTS.md](AGENTS.md) for creating a new project from this template, and
for building, flashing, commissioning and extending the firmware.
