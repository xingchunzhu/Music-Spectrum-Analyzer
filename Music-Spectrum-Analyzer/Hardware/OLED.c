/* OLED.c - SSD1306 I2C driver (uses SoftI2C0)
 *
 * Compatible with the user's SoftI2C0 implementation:
 *   uint8_t SoftI2C0_write(uint8_t addr, uint8_t reg, uint8_t* data, uint32_t len);
 *
 * OLED uses 7-bit I2C address 0x3C (0x3C << 1 == 0x78 when left-shifted).
 *
 * Font data is expected to be provided in oledfont.h (e.g. OLED_F8x16[][]).
 */

#include "Soft_I2C0.h"
#include "systick.h"
#include "oledfont.h"
#include <stdint.h>
#include <stddef.h>

#define OLED_I2C_ADDR  0x3C    /* 7-bit address */

/* Control bytes used by SSD1306 over I2C */
#define SSD1306_CONTROL_CMD  0x00
#define SSD1306_CONTROL_DATA 0x40

/* Forward declarations */
static void OLED_WriteCommand(uint8_t cmd);
static void OLED_WriteData(uint8_t dat);
static void OLED_WriteDataBuf(const uint8_t *buf, uint32_t len);

/* Public API (matching your previous naming) */

void OLED_SetCursor(uint8_t page, uint8_t col)
{
    /* page: 0..7  (each page = 8 vertical pixels)
       col : 0..127
    */
    OLED_WriteCommand(0xB0 | (page & 0x07));                 /* set page start address */
    OLED_WriteCommand(0x10 | ((col >> 4) & 0x0F));           /* set higher column address */
    OLED_WriteCommand(0x00 | (col & 0x0F));                  /* set lower column address */
}

void OLED_Clear(void)
{
    uint8_t page, col;
    uint8_t buf[16];

    /* we can write in chunks for speed; here 16 zeros per transfer */
    for (uint8_t i = 0; i < sizeof(buf); i++) buf[i] = 0x00;

    for (page = 0; page < 8; page++) {
        OLED_SetCursor(page, 0);
        for (col = 0; col < 128; col += sizeof(buf)) {
            OLED_WriteDataBuf(buf, sizeof(buf));
        }
    }
}

/* Display a single ASCII character using 8x16 font (OLED_F8x16)
   Line: 1..4 (each line contains two OLED pages), Column: 1..16
*/
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char)
{
    if (Char < ' ' || Char > '~') Char = ' ';           /* clamp to printable */
    uint8_t index = Char - ' ';
    uint8_t i;
    uint8_t page = (Line - 1) * 2;
    uint8_t col = (Column - 1) * 8;

    /* upper half (first 8 bytes) */
    OLED_SetCursor(page, col);
    for (i = 0; i < 8; i++) {
        OLED_WriteData(OLED_F8x16[index][i]);
    }

    /* lower half (next 8 bytes) */
    OLED_SetCursor(page + 1, col);
    for (i = 0; i < 8; i++) {
        OLED_WriteData(OLED_F8x16[index][i + 8]);
    }
}

/* Display a null-terminated ASCII string starting at given Line/Column */
void OLED_ShowString(uint8_t Line, uint8_t Column, const char *String)
{
    uint8_t pos = Column;
    for (size_t i = 0; String[i] != '\0'; i++) {
        OLED_ShowChar(Line, pos++, String[i]);
    }
}

/* pow function for integers */
uint32_t OLED_Pow(uint32_t X, uint32_t Y)
{
    uint32_t result = 1;
    while (Y--) result *= X;
    return result;
}

/* Show an unsigned decimal number (no sign) */
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    for (uint8_t i = 0; i < Length; i++) {
        uint8_t digit = (Number / OLED_Pow(10, Length - i - 1)) % 10;
        OLED_ShowChar(Line, Column + i, digit + '0');
    }
}

/* Show signed decimal number with leading sign (+/-).
   The sign occupies the first column, the numeric digits follow.
*/
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length)
{
    uint32_t unum;
    if (Number >= 0) {
        OLED_ShowChar(Line, Column, '+');
        unum = (uint32_t)Number;
    } else {
        OLED_ShowChar(Line, Column, '-');
        unum = (uint32_t)(-Number);
    }
    for (uint8_t i = 0; i < Length; i++) {
        uint8_t d = (unum / OLED_Pow(10, Length - i - 1)) % 10;
        OLED_ShowChar(Line, Column + 1 + i, d + '0');
    }
}

/* Show hexadecimal number (uppercase). Length = number of hex digits (1..8) */
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    for (uint8_t i = 0; i < Length; i++) {
        uint8_t nibble = (Number / OLED_Pow(16, Length - i - 1)) % 16;
        char c = (nibble < 10) ? (nibble + '0') : (nibble - 10 + 'A');
        OLED_ShowChar(Line, Column + i, c);
    }
}

/* Show binary (0/1) digits */
void OLED_ShowBinNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    for (uint8_t i = 0; i < Length; i++) {
        uint8_t bit = (Number / OLED_Pow(2, Length - i - 1)) % 2;
        OLED_ShowChar(Line, Column + i, bit + '0');
    }
}

/* Initialize OLED (SSD1306) */
void OLED_Init(void)
{
    /* power-up delay */
    delay_1ms(100);

    /* initialize software I2C used by OLED */
    SoftI2C0_init();

    /* Sequence below follows standard SSD1306 init for 128x64 */
    OLED_WriteCommand(0xAE); /* display off */

    OLED_WriteCommand(0xD5); /* set display clock divide ratio/oscillator frequency */
    OLED_WriteCommand(0x80);

    OLED_WriteCommand(0xA8); /* set multiplex ratio */
    OLED_WriteCommand(0x3F);

    OLED_WriteCommand(0xD3); /* set display offset */
    OLED_WriteCommand(0x00);

    OLED_WriteCommand(0x40); /* set start line addr */

    OLED_WriteCommand(0xA1); /* segment remap: A0/A1 for left-right */

    OLED_WriteCommand(0xC8); /* COM output scan direction */

    OLED_WriteCommand(0xDA); /* COM pins hardware configuration */
    OLED_WriteCommand(0x12);

    OLED_WriteCommand(0x81); /* contrast control */
    OLED_WriteCommand(0xCF);

    OLED_WriteCommand(0xD9); /* pre-charge period */
    OLED_WriteCommand(0xF1);

    OLED_WriteCommand(0xDB); /* VCOMH deselect level */
    OLED_WriteCommand(0x30);

    OLED_WriteCommand(0xA4); /* entire display ON (resume) */

    OLED_WriteCommand(0xA6); /* normal display (A7 for inverse) */

    OLED_WriteCommand(0x8D); /* charge pump */
    OLED_WriteCommand(0x14);

    OLED_WriteCommand(0xAF); /* display ON */

    OLED_Clear();
}

/* -------------------- Low-level write helpers using SoftI2C0 -------------------- */

/* Write one command byte (control = 0x00) */
static void OLED_WriteCommand(uint8_t cmd)
{
    /* SoftI2C0_write(addr, control_byte, &data, len) */
    /* Ignore return value here; for production you can check and retry on error */
    (void)SoftI2C0_write(OLED_I2C_ADDR, SSD1306_CONTROL_CMD, &cmd, 1);
}

/* Write one data byte (control = 0x40) */
static void OLED_WriteData(uint8_t dat)
{
    (void)SoftI2C0_write(OLED_I2C_ADDR, SSD1306_CONTROL_DATA, &dat, 1);
}

/* Write a buffer of data bytes (used for faster clears / images) */
static void OLED_WriteDataBuf(const uint8_t *buf, uint32_t len)
{
    /* SoftI2C0_write will send control byte (reg) then the bytes in buf */
    /* Note: Some SoftI2C0 implementations do ack per byte; this function assumes len is reasonable */
    /* Split into chunks if you worry about stack/driver limitations */
    (void)SoftI2C0_write(OLED_I2C_ADDR, SSD1306_CONTROL_DATA, (uint8_t *)buf, len);
}

/* -------------------- End of file -------------------- */
