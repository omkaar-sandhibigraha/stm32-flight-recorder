# STM32 Flight Data Recorder

A bare-metal, fault-tolerant **Flight Data Recorder** built on the **STM32 NUCLEO-F401RE** that logs **MPU-6050** (6-axis IMU) and **BMP280** (pressure, temperature, altitude) data with microsecond **`TIM5`** timestamps to a **FAT32 microSD card** over `SPI2` using FatFs. Designed to avoid dynamic allocation, keep ISRs minimal, detect sensor/SD faults without hanging, and bound power-cut data loss to ≤ 1 second via periodic `f_sync()`.

- **Demo Video:** [Watch on YouTube](https://youtu.be/-2qp_QZl92g)
- **Docs:** [Requirements](docs/requirements.md) · [Architecture](docs/architecture.md) · [Failure Table](docs/failure_table.md) · [DMA Mapping](docs/dma_mapping.md)

## Measured Results (`v1` — Bare-Metal Super-Loop)

| Metric / Test | Target | Measured |
| :--- | :--- | :--- |
| **IMU Logging Rate (`data/LOG001.CSV`)** | 100 Hz | **93.74 Hz** (`58,017` valid samples in `619.2 s` / 10 min 19 s) |
| **Barometer Logging Rate** | 25 Hz | **25 Hz** cached (updated every 40 ms) |
| **Sample Interval (`TIM5` 1 µs)** | ~10 ms / < 1 ms std | Mean **10.668 ms** · Std **8.133 ms** · Max **179.000 ms** |
| **Gaps > 15 ms (10-min soak)** | 0 | **7,106** (clustered at ~19–20 ms from blocking `SPI2` ~328 kHz writes) |
| **Power Cut Mid-Log (Fault Test 2)** | ≤ 1 s lost, readable | **PASS** — opens cleanly in Numbers/Python; 1 truncated tail row (`619220`) |
| **SD Removal Mid-Write (Fault Test 1)** | Detected & safe | **Partial / known limit** — fast-blink `LD2` (no hang); hot-plug retry returns `FR_DISK_ERR = 1`; MCU **RESET** returns `FR_OK = 0` |
| **`CONFIG.TXT` Override (`data/TEST50.CSV`)** | Rate & filename | **PASS** — `rate=50, file=TEST50.CSV` switched live timestamps to **20 ms (50 Hz)** |
| **I2C `SDA` Unplug (`data/I2CFLT.CSV`)** | No hang, flagged | **PASS** — **48 flagged rows** (`flags=1`, accel/gyro `0`) over ~5.1 s; auto-recovered at `28967.966 ms` |
| **Logic Analyzer I2C Verification** | 100 kHz, valid ACK/NAK | **PASS** — decoded `Read [0x76]` 6-byte burst @ `100 kHz` (`47.5%` duty) |
| **Flash Usage (`text + data`)** | — | **53,656 B** (52.4 KB / 512 KB = **10.2%**) |
| **RAM Usage (`data + bss`)** | — | **8,704 B** (8.5 KB / 96 KB = **8.9%**) |

## Verification Visuals

### 1. 10-Minute Timing Jitter Histogram (`TIM5`)
![Flight Data Recorder Timing Histogram](docs/jitter_hist.png)
- Most sample intervals cluster tightly at `10 ms` (`100 Hz`), with a secondary spike around `19–20 ms` (`7,106` gaps > `15 ms`, max `179.0 ms`) caused by blocking `SPI2` (`~328 kHz`) SD writes and 1 s `f_sync()` calls inside `main()`.

### 2. Decoded `I2C1` BMP280 Burst Read (`100 kHz` `SCL`, `ACK`…`NAK`)
![Decoded BMP280 I2C Read](docs/i2c_decoded_bmp280.png)
- `D0` (`SCL`) runs at `100 kHz` (white arrows mark rising-edge sampling; `47.5%` duty confirmed in the full capture). `D1` (`SDA`) shows a 6-byte read from the BMP280 (`0x76`): `0x56 + ACK` → `0xC5 + ACK` → `0x00 + ACK` → `0x80 + ACK` → `0x35 + ACK` → `0x00 + NAK` (`NAK` on the final byte ends the read cleanly).
- *Note:* the `9.25 µs` / `Duty: 8.55%` / `9.238 kHz` hover box sits over a single `SDA` data pulse, not the `SCL` clock.

### 3. Periodic `100 Hz` Polling Bursts & Blocking SD Flush Stall
![Decoded I2C Polling Bursts](docs/i2c_decoded_burst.png)
- Smaller `3`-packet bursts fire every `10 ms` (`100 Hz`, MPU-6050 only; cursor measures `9.5465 ms` / `104.679 Hz`). Wider `12`/`15`-packet bursts fire every `40 ms` (`25 Hz`) when the BMP280 read runs alongside the IMU.
- After `100 ms`, the next burst is delayed to ~`+16 ms` — a direct capture of `main()` stalling inside a blocking `SPI2` `f_write()`/`f_sync()` call (matching the `~19–20 ms` cluster in the jitter histogram above).

## Hardware Wiring (NUCLEO-F401RE)

| Module | Module Pin | Nucleo Pin | Notes |
| :--- | :--- | :--- | :--- |
| **GY-521 (MPU-6050)** | `VCC` / `GND` / `SCL` / `SDA` | `3V3` / `GND` / `PB8` (`D15`) / `PB9` (`D14`) | `I2C1` @ `0x68` |
| **BMP280** | `VCC` / `GND` / `SCL` / `SDA` | `3V3` / `GND` / `PB8` (`D15`) / `PB9` (`D14`) | Shared `I2C1` @ `0x76` |
| **microSD SPI Module** | `VCC` / `GND` / `SCK` / `MISO` / `MOSI` / `CS` | `5V`* / `GND` / `PB13` / `PB14` / `PB15` / `PB12` | `SPI2` (`CN10`); *`3V3` if no `AMS1117` regulator |
| **Status LED / Button** | On-board `LD2` / `B1` | `PA5` / `PC13` | Slow blink=paused, solid=logging, fast blink=SD error |

### Hardware Setup Photos

| Full Running Rig (`LD2` Solid Green) | Logic Analyzer Tapped on `I2C1` |
| :---: | :---: |
| ![Full Hardware Setup](docs/hardware/hardware_setup.jpg) | ![Logic Analyzer Setup](docs/hardware/logic_analyzer_setup.jpg) |
| **MPU-6050 & BMP280 (`I2C1` Breadboard)** | **microSD SPI Module (`SPI2`, 3.3 V Regulator)** |
| ![MPU-6050 and BMP280 Close-Up](docs/hardware/sensors_closeup.jpg) | ![microSD Module Close-Up](docs/hardware/microsd_module.jpg) |

## Repository Contents

| Path | Description |
| :--- | :--- |
| `firmware/` | STM32CubeIDE project (`main.c`, `mpu6050.c/.h`, `bmp280.c/.h`, `ring_buf.c/.h`, `fatfs_sd.c/.h`, FatFs, `firmware.ioc`) |
| `data/LOG001.CSV` | 10-min `100 Hz` soak log (`58,017` valid rows; final row `619220` truncated on deliberate power cut) |
| `data/TEST50.CSV` | `CONFIG.TXT` override proof (`rate=50, file=TEST50.CSV` -> `20 ms` / `50 Hz` rows) |
| `data/I2CFLT.CSV` | Live I2C `SDA` unplug & auto-recovery log (`48` `flags=1` rows over ~5.1 s) |
| `tools/analyse_log.py` | Computes sample rate, mean/std/max interval, gap counts (`> 15 ms`), and plots `docs/jitter_hist.png` (`matplotlib`) |
| `tools/serial_stress.py` | 100 KB macOS serial echo stress script from the earlier UART DMA milestone (`75ff8f3`) |
| `tests/` | Host PC unit tests (`test_ring_buf.c`, `test_parse_pwm.c` from `75ff8f3`) and synthetic CSV (`synth.csv`) |
| `docs/` | Requirements, Mermaid architecture diagram, failure table, DMA mapping, verification plots/captures, and `hardware/` photos |

## Build, Run & Analyse
1. Open **STM32CubeIDE** → `File -> Open Projects from File System...` → select `firmware/`.
2. Build & flash to **NUCLEO-F401RE** with a FAT32 microSD card (≤ 32 GB) inserted.
3. Optional: place `CONFIG.TXT` on the SD root (`rate=100`, `file=LOG001.CSV`).
4. Analyse logs on PC: `python3 tools/analyse_log.py data/LOG001.CSV` (or `--synth` to test against `tests/synth.csv`).
5. Run host ring buffer test: `gcc -Wall -Wextra -Ifirmware/Core/Inc firmware/Core/Src/ring_buf.c tests/test_ring_buf.c -o tests/test_ring_buf && ./tests/test_ring_buf`

## Known Limitations (`v1`)
- `SPI2` remains at the slow init prescaler (`128`, ~328 kHz) during logging, causing ~19–20 ms blocking flushes; speeding up `SPI2` post-mount and moving SD writes to a FreeRTOS task (`v2`) will eliminate these stalls.
- Both producer and consumer of `log_rb` run in `main()`'s single-threaded loop, so `f_write()`/`f_sync()` still block sensor sampling, and the single `0/1` `imu_due` flag drops any ticks missed during a stall.
- `flags` bit `1` (BMP280 error) and bit `2` (ring buffer drop) are reserved but not yet wired in `v1` (`bmp280_read()` return value is ignored; `drop_count` is only incremented in RAM).
- Hot-plug SD recovery returns `FR_DISK_ERR` on retry until MCU reset (no power-cycle MOSFET on the SD slot).
