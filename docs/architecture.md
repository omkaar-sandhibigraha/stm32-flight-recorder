# System Architecture — STM32 Flight Data Recorder (v1)

```mermaid
flowchart TD
    BOOT["Power On / Reset"] --> INIT["HAL_Init + 84 MHz Clock + Peripherals"]
    INIT --> MOUNT["Mount FAT32 SD (SPI2 + FatFs) & Read CONFIG.TXT"]
    MOUNT --> LOOP["main() Super-Loop"]
    TIM2["TIM2 ISR (1 kHz / 1 ms)"] -->|"10 ms: imu_due=1<br/>40 ms: baro_due=1<br/>1000 ms: sync_due=1"| LOOP
    TIM5["TIM5 (32-bit, 1 µs free-running)"] -->|"timestamp"| LOOP
    B1["B1 Button (PC13 EXTI, 50 ms debounce)"] -->|"toggle logging"| LOOP
    LOOP -->|"imu_due"| MPU["MPU-6050 (I2C1 @ 0x68, 3 retries)"]
    LOOP -->|"baro_due"| BMP["BMP280 (I2C1 @ 0x76, integer comp.)"]
    MPU --> FMT["snprintf CSV row (integer units)"]
    BMP --> FMT
    FMT --> RB["4096 B SPSC Ring Buffer"]
    RB -->|"avail >= 512 B"| FW["f_write() 512 B sector over SPI2"]
    LOOP -->|"sync_due"| FS["f_sync() every 1 s"]
    FW -.->|"FR_DISK_ERR"| REC["sd_ok=0, fast-blink LD2 (100 ms), retry f_mount every 2 s"]
```

## Bus & Pin Summary
- **`I2C1` (100 kHz, shared):** `PB8` (`SCL`), `PB9` (`SDA`) → MPU-6050 (`0x68`) + BMP280 (`0x76`)
- **`SPI2` (Prescaler 128, ~328 kHz):** `PB13` (`SCK`), `PB14` (`MISO`), `PB15` (`MOSI`), `PB12` (`CS`) → microSD FAT32 module (`SPI2` chosen to avoid conflict with `LD2` on `PA5`). Prescaler 128 is required during SD card initialization (`CMD0`/`ACMD41`) and kept constant in `v1`.
- **Timers:** `TIM2` (1 kHz ISR heartbeat setting lightweight flags), `TIM5` (32-bit 1 µs free-running timestamp counter)
- **UI:** `PA5` (`LD2` on-board green LED: slow blink = paused, solid = logging, fast blink = SD error), `PC13` (`B1` blue user button via `EXTI` — External Interrupt — toggles start/stop with 50 ms debounce)
- **Early bring-up leftovers in `main.c`:** `TIM3` PWM (`PA6`), `PA7` 1 kHz toggle in the `TIM2` callback, and `debug_counter` remain initialized from earlier bring-up tests and are unused by the logging path.

## Key Design Notes
- **512-byte sector batching:** SD cards store data in 512-byte physical blocks. Batching formatted CSV rows inside the 4096 B SPSC (Single-Producer, Single-Consumer) ring buffer avoids small-write overhead, though both push and pop execute inside `main()` so blocking `f_write()`/`f_sync()` calls still stall the loop.
- **`FR_DISK_ERR` error path:** Any failed `f_write()` or `f_sync()` sets `sd_ok = 0`, closes the file handle, switches `LD2` to 100 ms fast blink, and retries `f_mount()` every 2 s.
