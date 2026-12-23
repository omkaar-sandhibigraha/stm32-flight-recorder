# Requirements — STM32 Flight Data Recorder (v1)

## 1. Goal
Log IMU (MPU-6050) and barometer (BMP280) data with microsecond timestamps to a FAT32 microSD card at fixed rates, survive real-world faults without hanging, and verify timing with measured data.

## 2. Target Sampling Rates
- **IMU (MPU-6050, `I2C1` @ `0x68`):** 100 Hz (10 ms period)
- **Barometer (BMP280, `I2C1` @ `0x76`):** 25 Hz (40 ms period, cached for every IMU row)

## 3. File Format & CSV Schema
- **Filesystem:** FAT32 microSD card (≤ 32 GB) over `SPI2` (`PB12`–`PB15`)
- **Default log file:** `LOG001.CSV` (configurable via `CONFIG.TXT`: `rate=<10..200>`, `file=<8.3 name>`)
- **Header:** `ms,ax,ay,az,gx,gy,gz,pressure,temperature,altitude,flags`
- **Units:** integer scaling to avoid `newlib-nano` float `printf`:
  - `ms`: `TIM5` 32-bit counter @ 1 MHz (1 µs resolution, formatted `sec.usec`)
  - `ax,ay,az`: milli-g (±2 g, `/16384`)
  - `gx,gy,gz`: milli-deg/s (±250 °/s, `/131`)
  - `pressure`: Pa (Bosch integer compensation)
  - `temperature`: °C × 100 (Bosch integer compensation)
  - `altitude`: cm (barometric formula, `p0 = 101325 Pa`)
  - `flags`: bitmask (`bit 0` = I2C/IMU read error, `bit 1` = BMP280 error, `bit 2` = ring buffer drop)

## 4. Timing Budget & Buffering
- **`TIM2`:** 1 kHz (1 ms) ISR heartbeat sets lightweight flags (`imu_due`, `baro_due`, `sync_due`).
- **`TIM5`:** 32-bit free-running 1 µs stopwatch (wraps every ~71.5 min).
- **Ring buffer:** 4096-byte SPSC buffer decouples sensor formatting from SD writes.
- **SD flush:** Writes in **512-byte sectors** (matching physical SD block size) + `f_sync()` every **1 s**.
- **Measured (v1 bare-metal, `SPI2` Prescaler 128 / ~328 kHz):**
  - 58,017 samples in 619.2 s (**93.74 Hz** achieved vs 100 Hz target)
  - Mean interval: **10.668 ms** | Std: **8.133 ms** | Max: **179.000 ms**
  - Gaps > 15 ms: **7,106** (clustered at ~19–20 ms: 1 missed tick during blocking `SPI2` `f_write`/`f_sync`)

## 5. Failure Modes & Handling
- **I2C NACK / unplugged `SDA`:** 3 retries, 20 ms timeout, `DeInit`/`Init` on `HAL_BUSY`, sets `flags` bit `0`.
- **SD removed mid-write:** Detects `f_write`/`f_sync` error, fast-blinks `LD2` (100 ms), retries `f_mount` every 2 s.
- **Power cut mid-write:** `f_sync()` every 1 s bounds data loss to ≤ ~1 s and keeps FAT32 readable.
- **Ring buffer overflow:** Refuses overwrite, increments `drop_count`.
- **Bad/missing `CONFIG.TXT`:** Bounds-checked `sscanf`; falls back to `100 Hz` / `LOG001.CSV`.
