#include "fatfs_sd.h"

extern SPI_HandleTypeDef hspi2;

#define SD_CS_PORT   GPIOB
#define SD_CS_PIN    GPIO_PIN_12

#define CMD0    (0x40U + 0U)   /* GO_IDLE_STATE */
#define CMD8    (0x40U + 8U)   /* SEND_IF_COND */
#define CMD12   (0x40U + 12U)  /* STOP_TRANSMISSION */
#define CMD16   (0x40U + 16U)  /* SET_BLOCKLEN */
#define CMD17   (0x40U + 17U)  /* READ_SINGLE_BLOCK */
#define CMD18   (0x40U + 18U)  /* READ_MULTIPLE_BLOCK */
#define CMD24   (0x40U + 24U)  /* WRITE_BLOCK */
#define CMD55   (0x40U + 55U)  /* APP_CMD */
#define CMD58   (0x40U + 58U)  /* READ_OCR */
#define ACMD41  (0x40U + 41U)  /* SD_SEND_OP_COND */

#define CT_SD2   0x04U
#define CT_BLOCK 0x08U

static volatile DSTATUS Stat = STA_NOINIT;
static uint8_t CardType = 0U;

static void sd_select(void)   { HAL_GPIO_WritePin(SD_CS_PORT, SD_CS_PIN, GPIO_PIN_RESET); }
static void sd_deselect(void) { HAL_GPIO_WritePin(SD_CS_PORT, SD_CS_PIN, GPIO_PIN_SET); }

static uint8_t spi_xchg(uint8_t tx)
{
    uint8_t rx = 0xFFU;
    HAL_SPI_TransmitReceive(&hspi2, &tx, &rx, 1U, 50U);
    return rx;
}

static uint8_t sd_wait_ready(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    uint8_t res;
    do {
        res = spi_xchg(0xFFU);
    } while ((res != 0xFFU) && ((HAL_GetTick() - start) < timeout_ms));
    return res;
}

static uint8_t sd_send_cmd(uint8_t cmd, uint32_t arg)
{
    uint8_t res;
    if (cmd != CMD0 && cmd != CMD12) {
        sd_wait_ready(500U);
    }
    spi_xchg(cmd);
    spi_xchg((uint8_t)(arg >> 24U));
    spi_xchg((uint8_t)(arg >> 16U));
    spi_xchg((uint8_t)(arg >> 8U));
    spi_xchg((uint8_t)arg);

    uint8_t crc = 0x01U;
    if (cmd == CMD0) crc = 0x95U;
    if (cmd == CMD8) crc = 0x87U;
    spi_xchg(crc);

    if (cmd == CMD12) (void)spi_xchg(0xFFU);

    uint8_t n = 10U;
    do {
        res = spi_xchg(0xFFU);
    } while ((res & 0x80U) && (--n > 0U));
    return res;
}

static int sd_rx_datablock(uint8_t *buff, UINT btr)
{
    uint8_t token;
    uint32_t start = HAL_GetTick();
    do {
        token = spi_xchg(0xFFU);
    } while ((token == 0xFFU) && ((HAL_GetTick() - start) < 200U));

    if (token != 0xFEU) return 0;

    for (UINT i = 0U; i < btr; i++) {
        buff[i] = spi_xchg(0xFFU);
    }
    (void)spi_xchg(0xFFU); /* Discard CRC */
    (void)spi_xchg(0xFFU);
    return 1;
}

static int sd_tx_datablock(const uint8_t *buff, uint8_t token)
{
    if (sd_wait_ready(500U) != 0xFFU) return 0;
    spi_xchg(token);
    if (token != 0xFDU) {
        for (UINT i = 0U; i < 512U; i++) {
            (void)spi_xchg(buff[i]);
        }
        (void)spi_xchg(0xFFU); /* Dummy CRC */
        (void)spi_xchg(0xFFU);
        uint8_t resp = spi_xchg(0xFFU);
        if ((resp & 0x1FU) != 0x05U) return 0;
    }
    return 1;
}

DSTATUS SD_disk_initialize(BYTE drv)
{
    if (drv != 0U) return STA_NOINIT;

    sd_deselect();
    for (int i = 0; i < 10; i++) (void)spi_xchg(0xFFU); /* 80 dummy clocks */

    uint8_t ty = 0U;
    uint8_t cmd0_res = 0xFFU;
    sd_select();
    (void)spi_xchg(0xFFU); /* Idle clock after CS low */
    for (int tries = 0; tries < 3; tries++) {
        cmd0_res = sd_send_cmd(CMD0, 0U);
        if (cmd0_res == 1U) break;
    }

    if (cmd0_res == 1U) {
        if (sd_send_cmd(CMD8, 0x1AAU) == 1U) {
            uint8_t ocr[4];
            for (int i = 0; i < 4; i++) ocr[i] = spi_xchg(0xFFU);
            if (ocr[2] == 0x01U && ocr[3] == 0xAAU) {
                uint32_t start = HAL_GetTick();
                while ((HAL_GetTick() - start) < 1000U) {
                    if (sd_send_cmd(CMD55, 0U) <= 1U && sd_send_cmd(ACMD41, 1UL << 30) == 0U) {
                        break;
                    }
                }
                if (sd_send_cmd(CMD58, 0U) == 0U) {
                    for (int i = 0; i < 4; i++) ocr[i] = spi_xchg(0xFFU);
                    ty = (ocr[0] & 0x40U) ? (CT_SD2 | CT_BLOCK) : CT_SD2;
                }
            }
        }
    }
    sd_deselect();
    (void)spi_xchg(0xFFU);

    CardType = ty;
    Stat = (ty != 0U) ? 0U : STA_NOINIT;
    return Stat;
}

DSTATUS SD_disk_status(BYTE drv)
{
    if (drv != 0U) return STA_NOINIT;
    return Stat;
}

DRESULT SD_disk_read(BYTE drv, BYTE *buff, DWORD sector, UINT count)
{
    if (drv != 0U || count == 0U) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    if (!(CardType & CT_BLOCK)) sector *= 512U;

    sd_select();
    if (count == 1U) {
        if (sd_send_cmd(CMD17, sector) == 0U && sd_rx_datablock(buff, 512U)) {
            count = 0U;
        }
    } else {
        if (sd_send_cmd(CMD18, sector) == 0U) {
            do {
                if (!sd_rx_datablock(buff, 512U)) break;
                buff += 512U;
            } while (--count > 0U);
            (void)sd_send_cmd(CMD12, 0U);
        }
    }
    sd_deselect();
    (void)spi_xchg(0xFFU);
    return (count == 0U) ? RES_OK : RES_ERROR;
}

DRESULT SD_disk_write(BYTE drv, const BYTE *buff, DWORD sector, UINT count)
{
    if (drv != 0U || count == 0U) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    if (!(CardType & CT_BLOCK)) sector *= 512U;

    sd_select();
    while (count > 0U) {
        if (sd_send_cmd(CMD24, sector) != 0U || !sd_tx_datablock(buff, 0xFEU)) {
            break;
        }
        buff += 512U;
        sector += (CardType & CT_BLOCK) ? 1U : 512U;
        count--;
    }
    sd_deselect();
    (void)spi_xchg(0xFFU);
    return (count == 0U) ? RES_OK : RES_ERROR;
}

DRESULT SD_disk_ioctl(BYTE drv, BYTE ctrl, void *buff)
{
    if (drv != 0U) return RES_PARERR;
    if (Stat & STA_NOINIT) return RES_NOTRDY;

    DRESULT res = RES_ERROR;
    sd_select();
    switch (ctrl) {
        case CTRL_SYNC:
            if (sd_wait_ready(500U) == 0xFFU) res = RES_OK;
            break;
        case GET_SECTOR_SIZE:
            *(WORD *)buff = 512U;
            res = RES_OK;
            break;
        case GET_BLOCK_SIZE:
            *(DWORD *)buff = 1U;
            res = RES_OK;
            break;
        default:
            res = RES_PARERR;
            break;
    }
    sd_deselect();
    (void)spi_xchg(0xFFU);
    return res;
}
