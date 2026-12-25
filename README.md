# STM32 Flight Data Recorder

A bare-metal, fault-tolerant **Flight Data Recorder** built on the **STM32 NUCLEO-F401RE** that logs **MPU-6050** (6-axis IMU) and **BMP280** (pressure, temperature, altitude) data with microsecond **`TIM5`** timestamps to a **FAT32 microSD card** over `SPI2` using FatFs. Designed to avoid dynamic allocation, keep ISRs minimal, detect sensor/SD faults without hanging, and bound power-cut data loss to ≤ 1 second via periodic `f_sync()`.

- **Demo Video (2 min):** `<paste unlisted YouTube link before tagging v1.0>`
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

### 2. Decoded `I2C1` BMP280 Burst Read (`100 kHz` `SCL`, `ACK`…`NAK`)
![Decoded BMP280 I2C Read](docs/i2c_decoded_bmp280.png)

### 3. Periodic `100 Hz` Polling Bursts & Blocking SD Flush Stall
![Decoded I2C Polling Bursts](docs/i2c_decoded_burst.png)

## Hardware Wiring (NUCLEO-F401RE)

| Module | Module Pin | Nucleo Pin | Notes |
| :--- | :--- | :--- | :--- |
| **GY-521 (MPU-6050)** | `VCC` / `GND` / `SCL` / `SDA` | `3V3` / `GND` / `PB8` (`D15`) / `PB9` (`D14`) | `I2C1` @ `0x68` |
| **BMP280** | `VCC` / `GND` / `SCL` / `SDA` | `3V3` / `GND` / `PB8` (`D15`) / `PB9` (`D14`) | Shared `I2C1` @ `0x76` |
| **microSD SPI Module** | `VCC` / `GND` / `SCK` / `MISO` / `MOSI` / `CS` | `5V`* / `GND` / `PB13` / `PB14` / `PB15` / `PB12` | `SPI2` (`CN10`); *`3V3` if no `AMS1117` regulator |
| **Status LED / Button** | On-board `LD2` / `B1` | `PA5` / `PC13` | Slow blink=paused, solid=logging, fast blink=SD error |

## Build, Run & Analyse
1. Open **STM32CubeIDE** → `File -> Open Projects from File System...` → select `firmware/`.
2. Build & flash to **NUCLEO-F401RE** with a FAT32 microSD card (≤ 32 GB) inserted.
3. Optional: place `CONFIG.TXT` on the SD root (`rate=100`, `file=LOG001.CSV`).
4. Analyse logs on PC: `python3 tools/analyse_log.py data/LOG001.CSV`

## Known Limitations (`v1`)
- `SPI2` remains at the slow init prescaler (`128`, ~328 kHz) during logging, causing ~19–20 ms blocking flushes; speeding up `SPI2` post-mount and moving SD writes to a FreeRTOS task (`v2`) will eliminate these stalls.
- Hot-plug SD recovery returns `FR_DISK_ERR` on retry until MCU reset (no power-cycle MOSFET on the SD slot).
