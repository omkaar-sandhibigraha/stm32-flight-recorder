# STM32 Flight Data Recorder (v1)

A bare-metal **Flight Data Recorder** built on an **STM32 NUCLEO-F401RE** that logs **MPU-6050 IMU** (100 Hz target) and **BMP280 barometer** (25 Hz) telemetry with **1 µs `TIM5` timestamps** to a FAT32 microSD card in 512-byte sectors using **FatFs**, with `f_sync()` every 1 s and explicit fault detection.

- **Demo video:** `<add unlisted YouTube link>`
- **Architecture:** `TIM2` 1 kHz ISR flags → `main()` reads I2C1 sensors (`mpu6050`, `bmp280`) → 4096-byte SPSC ring buffer → 512-byte `SPI2` FatFs writes + 1 s `f_sync()`

## Measured Results (10-Minute Soak Run — `data/LOG001.CSV`)

| Metric | Target | Measured |
| :--- | :--- | :--- |
| Valid Samples Logged | ~60,000 | **58,017** (619.2 s; 1 truncated power-cut tail row skipped) |
| Achieved IMU Rate | 100 Hz | **93.74 Hz** |
| Barometer Update Rate | 25 Hz | **25 Hz** (cached) |
| Mean Sample Interval (`TIM5`) | 10.0 ms | **10.668 ms** |
| Std Dev Interval | < 1 ms | **8.133 ms** |
| Max Interval (worst SD stall) | < 1 ms | **179.000 ms** |
| Gaps > 15 ms | 0 | **7,106** *(mostly ~19–20 ms during blocking 328 kHz `SPI2` flush)* |
| Power-Cut Survival | Readable, ≤ 1 s lost | **PASS** (58,017 rows intact; opens cleanly in Numbers & Python) |
| SD Removal Mid-Write | Detected & recoverable | Fast-blink (`FR_DISK_ERR = 1` on hot-plug retry; `FR_OK = 0` on RESET) |
| Flash / RAM Usage | — | `<run arm-none-eabi-size>` |

![FDR Timing Histogram](docs/jitter_hist.png)

## Hardware Wiring (NUCLEO-F401RE)

| Module | Module Pin | Nucleo Pin | Notes |
| :--- | :--- | :--- | :--- |
| **GY-521 (MPU-6050)** | `VCC` / `GND` / `SCL` / `SDA` | `3V3` / `GND` / `PB8` (`D15`) / `PB9` (`D14`) | `I2C1` @ `0x68` |
| **BMP280** | `VCC` / `GND` / `SCL` / `SDA` | `3V3` / `GND` / `PB8` (`D15`) / `PB9` (`D14`) | Shared `I2C1` @ `0x76` |
| **microSD SPI Module** | `VCC` / `GND` / `SCK` / `MISO` / `MOSI` / `CS` | `5V` (or `3V3` if no regulator) / `GND` / `PB13` / `PB14` / `PB15` / `PB12` | `SPI2` (`CN10`) |
| **Status LED / Button** | On-board `LD2` / `B1` | `PA5` / `PC13` | Slow blink=idle, solid=log, fast blink=SD error |

## Build & Run
1. Import `firmware/` into **STM32CubeIDE** (`File -> Open Projects from File System...`).
2. Build & flash to **NUCLEO-F401RE** with a FAT32 microSD card (≤ 32 GB) inserted.
3. Optional: place `CONFIG.TXT` on the SD root (`rate=100`, `file=LOG001.CSV`).
4. Analyse logs on PC: `python3 tools/analyse_log.py data/LOG001.CSV`

## Known Limitations (v1)
- `SPI2` runs at the slow initialization prescaler (`128`, ~328 kHz) during logging, causing ~19–20 ms blocking flushes; speeding up `SPI2` after `f_mount()` and moving SD writes to a FreeRTOS task (v2) will eliminate these stalls.
- Hot-plug SD recovery returns `FR_DISK_ERR` on retry until MCU reset (no power-cycle MOSFET on the SD slot).
- Cut-list items deferred to v2: `-O0`/`-O2` comparison, HardFault D2, `cppcheck`, GitHub Actions CI, ADC stretch.
