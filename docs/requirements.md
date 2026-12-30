# Requirements — STM32 Flight Data Recorder (v1)

## 1. Purpose
Log 6-axis IMU (**MPU-6050**) and barometer (**BMP280**) telemetry with microsecond timestamps to a **FAT32 microSD card** on an **STM32 NUCLEO-F401RE**, while surviving common hardware faults without hanging and bounding power-cut data loss to <= 1 second.

## 2. Target Sampling Rates
- **IMU (Inertial Measurement Unit, MPU-6050):** `100 Hz` (`10 ms` period via `TIM2` flag)
- **Barometer (BMP280):** `25 Hz` (`40 ms` period, cached into every IMU row)
- **Configurable rate:** `CONFIG.TXT` supports `rate=<10..200>` Hz (`imu_period_ms = 1000U / rate`). Integer division quantizes non-divisor rates (e.g., `150 Hz` -> `6 ms` = `166.7 Hz`).

## 3. Output Format & Units
- **Filesystem:** FAT32 microSD card (<= 32 GB) over `SPI2` (`PB12`–`PB15`)
- **Default log file:** `LOG001.CSV` (configurable via `CONFIG.TXT`: `rate=<10..200>`, `file=<8.3 DOS filename>`)
- **Header:** `ms,ax,ay,az,gx,gy,gz,pressure,temperature,altitude,flags`
- **Units:** integer formatting avoids `newlib-nano` float `printf` (`-u _printf_float`):
  - `ms`: `TIM5` 32-bit counter @ 1 MHz (1 µs resolution, wraps at ~71.6 min), formatted as **`ms.usec`** (`ts_us / 1000U` and `ts_us % 1000U`, e.g., `305.532`)
  - `ax,ay,az`: milli-g (+/-2 g, `/ 16384`)
  - `gx,gy,gz`: milli-deg/s (+/-250 deg/s, `/ 131`)
  - `pressure`: Pa (Bosch 32-bit integer compensation)
  - `temperature`: degC x 100 (Bosch 32-bit integer compensation)
  - `altitude`: cm (barometric formula with sea-level reference `p0 = 101325 Pa`; computed once per baro read using `double pow()` in `bmp280.c`)
  - `flags`: bitmask:
    - `bit 0` (`1`): I2C / MPU-6050 read error (**active in `v1`**)
    - `bit 1` (`2`): BMP280 read error (**reserved / not yet wired in `v1`** — `bmp280_read()` return value is currently ignored)
    - `bit 2` (`4`): ring buffer drop (**reserved / not yet wired in `v1`** — `drop_count` is incremented in RAM only)

## 4. Timing Budget & Buffering (`v1` Actual Behavior)
- **`TIM2`:** 1 kHz (1 ms) ISR (Interrupt Service Routine) sets single-byte `volatile` flags (`imu_due`, `baro_due`, `sync_due`). Because `imu_due` is a `0/1` flag, any ticks missed while `main()` is blocked inside SD writes are silently lost.
- **`TIM5`:** 32-bit free-running 1 µs stopwatch (wraps every ~71.6 min).
- **Ring buffer:** 4096-byte static SPSC (Single-Producer, Single-Consumer; usable capacity = `4095` B) buffer that batches formatted CSV rows into **512-byte SD sectors**. Because both push and pop run inside `main()`'s single-threaded `while (1)` loop, it reduces small-write overhead but does **not** decouple timing while `f_write()` / `f_sync()` block.
- **SD flush:** `f_write()` in 512-byte blocks (matching SD physical sector size) + `f_sync()` every 1 s.
- **Measured (`v1`, `SPI2` prescaler 128 / ~328 kHz):**
  - `58,017` valid samples in `619.2 s` (**93.74 Hz** achieved vs 100 Hz target)
  - Mean interval: **10.668 ms** | Std: **8.133 ms** | Max: **179.000 ms**
  - Gaps > 15 ms: **7,106** (clustered at ~19–20 ms: 1 missed tick during blocking `SPI2` writes)

## 5. Failure Modes & Handling
- **I2C NACK (no acknowledge) / unplugged `SDA`:** 3 retries, 20 ms timeout, `DeInit`/`Init` on `HAL_BUSY`, sets `flags` bit `0`, keeps running.
- **SD removed mid-write:** Detects `f_write()` / `f_sync()` error, fast-blinks `LD2` (100 ms), retries `f_mount()` every 2 s. *(Hot-plug retry returns `FR_DISK_ERR` without a slot power-cycle; MCU RESET recovers cleanly.)*
- **Power cut mid-write:** `f_sync()` every 1 s bounds data loss to <= ~1 s and keeps FAT32 readable.
- **Ring buffer overflow:** Refuses overwrite and increments `drop_count` in RAM (not yet logged to CSV `flags` bit 2 in `v1`).
- **Bad/missing `CONFIG.TXT`:** Bounds-checked `sscanf`; falls back to `100 Hz` / `LOG001.CSV`.
