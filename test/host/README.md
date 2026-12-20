# Host tests

Unit tests that build and run on the PC with MSVC, without the ESP32. ESP-IDF's NVS is replaced by an
in-memory fake (`fake/`), so `src/store.c` and the code that uses it can be tested here.

Run from the project folder:

    test\host\run.bat            :: new random seed each run
    test\host\run.bat 12345      :: repeat a run's random values

Each `test_*.c` here builds into its own program in `build/` (ignored by git), linked with the host-buildable
sources listed in `run.bat` (`UNITS`). Checks and random values come from `check.h`.

The fake NVS (`fake/fake_nvs.h`) keeps values until `nvs_commit`; `fake_nvs_reboot()` drops what was not
committed. It also lets a test force errors (full flash, failed open or set) and read the counters.

It tests the logic, not the flash: wear, page layout and real power loss need the board (`pio test`).

PlatformIO ignores this folder: its test runner only picks up folders named `test_*`.
