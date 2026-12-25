# DMA Mapping — USART2 (RM0368, STM32F401RE)

Fixed in silicon per ST Reference Manual **RM0368** (DMA1 request mapping table):

| Peripheral Request | DMA Controller | Stream | Channel | Mode | Role |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **`USART2_RX`** | `DMA1` | **Stream 5** | **Channel 4** | Circular | Continuous zero-CPU-interrupt serial receive (`dma_rx_buf[1024]`) |
| **`USART2_TX`** | `DMA1` | **Stream 6** | **Channel 4** | Normal | Non-blocking serial transmit |

## Circular RX Ring Buffer Pattern
- Hardware register `NDTR` counts **down** from `DMA_RX_SIZE` to `0` as bytes arrive.
- `main()` computes the live write index without modifying `NDTR`:
  ```c
  size_t dma_head = DMA_RX_SIZE - __HAL_DMA_GET_COUNTER(huart2.hdmarx);
  ```
- Only `main()` advances `dma_rx_tail`, draining new bytes into the SPSC ring buffer (`app_rx_rb`).
