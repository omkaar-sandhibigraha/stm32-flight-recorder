# DMA Mapping — USART2 (RM0368, STM32F401RE)

Hardware DMA (Direct Memory Access) stream/channel assignments are fixed in silicon per ST Reference Manual **RM0368** (DMA1 request mapping table).

| Peripheral Request | DMA Controller | Stream | Channel | CubeMX Mode | Status in Final Firmware (`v1`) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **`USART2_RX`** | `DMA1` | **Stream 5** | **Channel 4** | Circular | Configured in `stm32f4xx_hal_msp.c`, **not started** in `main.c` |
| **`USART2_TX`** | `DMA1` | **Stream 6** | **Channel 4** | Normal | Configured in `stm32f4xx_hal_msp.c`, **not started** in `main.c` |

## Current Usage in Final `v1` Firmware
- The final `main.c` only uses blocking `HAL_UART_Transmit()` for serial status/debug logging over `USART2` (`115200 8N1`).
- It does **not** call `HAL_UART_Receive_DMA()` or `HAL_UART_Transmit_DMA()`.
- Both DMA handles (`hdma_usart2_rx`, `hdma_usart2_tx`) remain initialized by CubeMX in `MX_DMA_Init()` / `HAL_UART_MspInit()` from the earlier UART DMA bring-up milestone (preserved in git history at commit `75ff8f3`).
