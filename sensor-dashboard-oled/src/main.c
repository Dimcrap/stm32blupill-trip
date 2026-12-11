#include "stm32f103xb.h"
#include "../include/stm32f1xx.h"
#include <stdint.h>
#include <string.h>
#include <stdio.h>










static void clock_init(void)
{
    RCC->CR |= RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY));


    FLASH -> ACR |= FLASH_ACR_LATENCY_2 ;

    RCC->CFGR |=  RCC_CFGR_PLLSRC ;
    RCC->CFGR |=  RCC_CFGR_PLLMULL9 ;

    RCC->CFGR |= RCC_CFGR_PPRE1_DIV2;

    RCC->CR |= RCC_CR_PLLON;
    while ( !(RCC->CR & RCC_CR_PLLRDY) );


    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL);

}

static void pwm_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;


    GPIOA->CRL &= ~(0xF << 0);
    GPIOA->CRL |= (0xB << 0);

    TIM2->PSC = 72 - 1;
    TIM2->ARR = 1000 - 1;
    TIM2->CCR1 = 0;

    TIM2->CCMR1 |= (0x6 << 4) | TIM_CCMR1_OC1PE;
    TIM2->CCER |= TIM_CCER_CC1E;  /* Enable CH1 output */
    TIM2->CR1 |= TIM_CR1_CEN;     /* Start timer */
}


static void spi1_init(void){
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN | RCC_APB2ENR_IOPAEN;
    /* PA5 (SCK): AF push-pull, 50 MHz */
    /* PA7 (MOSI): AF push-pull, 50 MHz */
    /* PA6 (MISO): Input floating (not used for OLED, but configure anyway) */
    GPIOA->CRL &= ~((0xF << 20) | (0xF << 24) | (0xF << 28));
    GPIOA->CRL |=  ((0xB << 20) | (0x4 << 24) | (0xB << 28));
    /* PA4 (CS), PA3 (DC), PA2 (RST): GPIO output push-pull, 50 MHz */
    GPIOA->CRL &= ~((0xF << 8) | (0xF << 12) | (0xF << 16));
    GPIOA->CRL |=  ((0x3 << 8) | (0x3 << 12) | (0x3 << 16));

    /* CS high (deselected), RST high (not in reset) */
    GPIOA->BSRR = (1 << 4) | (1 << 2);
    /* PA4 (CS), PA3 (DC), PA2 (RST): GPIO output push-pull, 50 MHz */
    GPIOA->CRL &= ~((0xF << 8) | (0xF << 12) | (0xF << 16));
    GPIOA->CRL |=  ((0x3 << 8) | (0x3 << 12) | (0x3 << 16));

    /* CS high (deselected), RST high (not in reset) */
    GPIOA->BSRR = (1 << 4) | (1 << 2);
}

static uint8_t spi1_transfer( uint8_t data ){
    while (!(SPI1->SR & SPI_SR_TXE));
    SPI1->DR = data;
    while (!(SPI1->SR & SPI_SR_RXNE));
    return (uint8_t)SPI1->DR;
}

static void spi1_send_buf(const uint8_t *buf, uint16_t len) {
    for (uint16_t i = 0; i < len; i++) {
        spi1_transfer(buf[i]);
    }
}

#define OLED_CS_LOW()    GPIOA->BRR = (1 << 4)
#define OLED_CS_HIGH()   GPIOA->BSRR = (1 << 4)
#define OLED_DC_CMD()    GPIOA->BRR = (1 << 3)
#define OLED_DC_DATA()   GPIOA->BSRR = (1 << 3)
#define OLED_RST_LOW()   GPIOA->BRR = (1 << 2)
#define OLED_RST_HIGH()  GPIOA->BSRR = (1 << 2)

static uint8_t framebuffer[1024];  /* 128x64 / 8 = 1024 bytes */


void oled_cmd(uint8_t cmd) {
    OLED_DC_CMD();
    OLED_CS_LOW();
    spi1_transfer(cmd);
    OLED_CS_HIGH();
}


void oled_init(void) {
    /* Hardware reset */
    OLED_RST_LOW();
    for (volatile int i = 0; i < 100000; i++);
    OLED_RST_HIGH();
    for (volatile int i = 0; i < 100000; i++);

    oled_cmd(0xAE);  /* Display off */
    oled_cmd(0xD5);  /* Set clock divide */
    oled_cmd(0x80);
    oled_cmd(0xA8);  /* Set multiplex ratio */
    oled_cmd(0x3F);  /* 64 lines */
    oled_cmd(0xD3);  /* Set display offset */
    oled_cmd(0x00);
    oled_cmd(0x40);  /* Set start line to 0 */
    oled_cmd(0x8D);  /* Charge pump */
    oled_cmd(0x14);  /* Enable charge pump */
    oled_cmd(0x20);  /* Memory addressing mode */
    oled_cmd(0x00);  /* Horizontal addressing */
    oled_cmd(0xA1);  /* Segment remap (flip horizontal) */
    oled_cmd(0xC8);  /* COM scan direction (flip vertical) */
    oled_cmd(0xDA);  /* COM pins config */
    oled_cmd(0x12);
    oled_cmd(0x81);  /* Set contrast */
    oled_cmd(0xCF);
    oled_cmd(0xD9);  /* Pre-charge period */
    oled_cmd(0xF1);
    oled_cmd(0xDB);  /* VCOMH deselect level */
    oled_cmd(0x40);
    oled_cmd(0xA4);  /* Display from RAM */
    oled_cmd(0xA6);  /* Normal display (not inverted) */
    oled_cmd(0xAF);  /* Display on */
}

void oled_update(void) {
    oled_cmd(0x21); oled_cmd(0); oled_cmd(127);  /* Column range */
    oled_cmd(0x22); oled_cmd(0); oled_cmd(7);    /* Page range */

    OLED_DC_DATA();
    OLED_CS_LOW();
    spi1_send_buf(framebuffer, 1024);
    OLED_CS_HIGH();
}


void oled_clear(void) {
    memset(framebuffer, 0, sizeof(framebuffer));
}

void oled_pixel(uint8_t x, uint8_t y, uint8_t on) {
    if (x >= 128 || y >= 64) return;
    if (on) {
        framebuffer[x + (y / 8) * 128] |= (1 << (y % 8));
    } else {
        framebuffer[x + (y / 8) * 128] &= ~(1 << (y % 8));
    }
}

/* 5x7 font: 5 column bytes for each character from ' ' (0x20) to '~'.
 * Take the table from any open SSD1306 or GFX library (about 475 bytes). */
extern const uint8_t font5x7[95][5] = {
{0x00, 0x00, 0x00, 0x00, 0x00} // (space}
,{0x00, 0x00, 0x5F, 0x00, 0x00} // !}
,{0x00, 0x07, 0x00, 0x07, 0x00} // "}
,{0x14, 0x7F, 0x14, 0x7F, 0x14} // #}
,{0x24, 0x2A, 0x7F, 0x2A, 0x12} // $}
,{0x23, 0x13, 0x08, 0x64, 0x62} // %}
,{0x36, 0x49, 0x55, 0x22, 0x50} // &}
,{0x00, 0x05, 0x03, 0x00, 0x00} // '}
,{0x00, 0x1C, 0x22, 0x41, 0x00} // (}
,{0x00, 0x41, 0x22, 0x1C, 0x00} // )}
,{0x08, 0x2A, 0x1C, 0x2A, 0x08} // *}
,{0x08, 0x08, 0x3E, 0x08, 0x08} // +}
,{0x00, 0x50, 0x30, 0x00, 0x00} // ,}
,{0x08, 0x08, 0x08, 0x08, 0x08} // -}
,{0x00, 0x60, 0x60, 0x00, 0x00} // .}
,{0x20, 0x10, 0x08, 0x04, 0x02} // /}
,{0x3E, 0x51, 0x49, 0x45, 0x3E} // 0}
,{0x00, 0x42, 0x7F, 0x40, 0x00} // 1}
,{0x42, 0x61, 0x51, 0x49, 0x46} // 2}
,{0x21, 0x41, 0x45, 0x4B, 0x31} // 3}
,{0x18, 0x14, 0x12, 0x7F, 0x10} // 4}
,{0x27, 0x45, 0x45, 0x45, 0x39} // 5}
,{0x06, 0x49, 0x49, 0x29, 0x1E} // 9}
,{0x3C, 0x4A, 0x49, 0x49, 0x30} // 6}
,{0x01, 0x71, 0x09, 0x05, 0x03} // 7}
,{0x36, 0x49, 0x49, 0x49, 0x36} // 8}
,{0x00, 0x36, 0x36, 0x00, 0x00} // :}
,{0x00, 0x56, 0x36, 0x00, 0x00} // ;}
,{0x00, 0x08, 0x14, 0x22, 0x41} // <}
,{0x14, 0x14, 0x14, 0x14, 0x14} // =}
,{0x41, 0x22, 0x14, 0x08, 0x00} // >}
,{0x02, 0x01, 0x51, 0x09, 0x06} // ?}
,{0x32, 0x49, 0x79, 0x41, 0x3E} // @}
,{0x7E, 0x11, 0x11, 0x11, 0x7E} // A}
,{0x7F, 0x49, 0x49, 0x49, 0x36} // B}
,{0x3E, 0x41, 0x41, 0x41, 0x22} // C}
,{0x7F, 0x41, 0x41, 0x22, 0x1C} // D}
,{0x7F, 0x49, 0x49, 0x49, 0x41} // E}
,{0x7F, 0x09, 0x09, 0x01, 0x01} // F}
,{0x3E, 0x41, 0x41, 0x51, 0x32} // G}
,{0x7F, 0x08, 0x08, 0x08, 0x7F} // H}
,{0x00, 0x41, 0x7F, 0x41, 0x00} // I}
,{0x20, 0x40, 0x41, 0x3F, 0x01} // J}
,{0x7F, 0x08, 0x14, 0x22, 0x41} // K}
,{0x7F, 0x40, 0x40, 0x40, 0x40} // L}
,{0x7F, 0x02, 0x04, 0x02, 0x7F} // M}
,{0x7F, 0x04, 0x08, 0x10, 0x7F} // N}
,{0x3E, 0x41, 0x41, 0x41, 0x3E} // O}
,{0x7F, 0x09, 0x09, 0x09, 0x06} // P}
,{0x3E, 0x41, 0x51, 0x21, 0x5E} // Q}
,{0x7F, 0x09, 0x19, 0x29, 0x46} // R}
,{0x46, 0x49, 0x49, 0x49, 0x31} // S}
,{0x01, 0x01, 0x7F, 0x01, 0x01} // T}
,{0x3F, 0x40, 0x40, 0x40, 0x3F} // U}
,{0x1F, 0x20, 0x40, 0x20, 0x1F} // V}
,{0x7F, 0x20, 0x18, 0x20, 0x7F} // W}
,{0x63, 0x14, 0x08, 0x14, 0x63} // X}
,{0x03, 0x04, 0x78, 0x04, 0x03} // Y}
,{0x61, 0x51, 0x49, 0x45, 0x43} // Z}
,{0x7D, 0x12, 0x12, 0x7D, 0x00} // Ä}
,{0x3D, 0x42, 0x42, 0x42, 0x3D} // Ö}
,{0x3D, 0x40, 0x40, 0x40, 0x3D} // Ü}
,{0x00, 0x00, 0x7F, 0x41, 0x41} // [}
,{0x02, 0x04, 0x08, 0x10, 0x20} // "\"}
,{0x41, 0x41, 0x7F, 0x00, 0x00} // ]}
,{0x04, 0x02, 0x01, 0x02, 0x04} // ^}
,{0x40, 0x40, 0x40, 0x40, 0x40} // _}
,{0x00, 0x01, 0x02, 0x04, 0x00} // `}
,{0x20, 0x54, 0x54, 0x54, 0x78} // a}
,{0x7F, 0x48, 0x44, 0x44, 0x38} // b}
,{0x38, 0x44, 0x44, 0x44, 0x20} // c}
,{0x38, 0x44, 0x44, 0x48, 0x7F} // d}
,{0x38, 0x54, 0x54, 0x54, 0x18} // e}
,{0x08, 0x7E, 0x09, 0x01, 0x02} // f}
,{0x08, 0x14, 0x54, 0x54, 0x3C} // g}
,{0x7F, 0x08, 0x04, 0x04, 0x78} // h}
,{0x00, 0x44, 0x7D, 0x40, 0x00} // i}
,{0x20, 0x40, 0x44, 0x3D, 0x00} // j}
,{0x00, 0x7F, 0x10, 0x28, 0x44} // k}
,{0x00, 0x41, 0x7F, 0x40, 0x00} // l}
,{0x7C, 0x04, 0x18, 0x04, 0x78} // m}
,{0x7C, 0x08, 0x04, 0x04, 0x78} // n}
,{0x38, 0x44, 0x44, 0x44, 0x38} // o}
,{0x7C, 0x14, 0x14, 0x14, 0x08} // p}
,{0x08, 0x14, 0x14, 0x18, 0x7C} // q}
,{0x7C, 0x08, 0x04, 0x04, 0x08} // r}
,{0x48, 0x54, 0x54, 0x54, 0x20} // s}
,{0x04, 0x3F, 0x44, 0x40, 0x20} // t}
,{0x3C, 0x40, 0x40, 0x20, 0x7C} // u}
,{0x1C, 0x20, 0x40, 0x20, 0x1C} // v}
,{0x3C, 0x40, 0x30, 0x40, 0x3C} // w}
,{0x44, 0x28, 0x10, 0x28, 0x44} // x}
,{0x0C, 0x50, 0x50, 0x50, 0x3C} // y}
,{0x44, 0x64, 0x54, 0x4C, 0x44} // z}
};

void oled_char(uint8_t x, uint8_t y, char c) {
    if (c < ' ' || c > '~') c = '?';
    for (uint8_t col = 0; col < 5; col++) {
        uint8_t bits = font5x7[c - ' '][col];
        for (uint8_t row = 0; row < 7; row++) {
            oled_pixel(x + col, y + row, (bits >> row) & 1);
        }
    }
}

void oled_string(uint8_t x, uint8_t y, const char *str) {
    while (*str && x <= 122) {
        oled_char(x, y, *str++);
        x += 6;                          /* 5 columns and a space */
    }
}


static void i2c1_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN | RCC_APB2ENR_AFIOEN;
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;

    /* PB6 (SCL), PB7 (SDA): AF open-drain, 50 MHz */
    GPIOB->CRL &= ~((0xF << 24) | (0xF << 28));
    GPIOB->CRL |=  ((0xF << 24) | (0xF << 28));

    /* Reset I2C peripheral */
    I2C1->CR1 |= I2C_CR1_SWRST;
    I2C1->CR1 &= ~I2C_CR1_SWRST;

    I2C1->CR2 = 36;               /* APB1 frequency in MHz */
    I2C1->CCR = I2C_CCR_FS        /* Fast mode */
    | I2C_CCR_DUTY      /* 16:9 duty cycle */
    | 4;                /* 36 MHz / (25 * 4) = 360 kHz (CCR = 3 would give 480 kHz) */
    I2C1->TRISE = 11;             /* Max rise time: (300ns / 27.7ns) + 1 */

    I2C1->CR1 |= I2C_CR1_PE;     /* Enable I2C */
}



uint8_t i2c1_read_reg(uint8_t addr, uint8_t reg) {
    uint8_t data;

    /* Send START */
    I2C1->CR1 |= I2C_CR1_START;
    while (!(I2C1->SR1 & I2C_SR1_SB));

    /* Send slave address (write) */
    I2C1->DR = (addr << 1) | 0;
    while (!(I2C1->SR1 & I2C_SR1_ADDR));
    (void)I2C1->SR2;  /* Clear ADDR flag */

    /* Send register address */
    I2C1->DR = reg;
    while (!(I2C1->SR1 & I2C_SR1_TXE));

    /* Repeated START */
    I2C1->CR1 |= I2C_CR1_START;
    while (!(I2C1->SR1 & I2C_SR1_SB));

    /* Send slave address (read) */
    I2C1->DR = (addr << 1) | 1;
    I2C1->CR1 &= ~I2C_CR1_ACK;   /* NACK after one byte */
    while (!(I2C1->SR1 & I2C_SR1_ADDR));
    (void)I2C1->SR2;

    /* Send STOP */
    I2C1->CR1 |= I2C_CR1_STOP;

    /* Wait for data */
    while (!(I2C1->SR1 & I2C_SR1_RXNE));
    data = (uint8_t)I2C1->DR;

    return data;
}


extern volatile uint32_t systick_ms;

int i2c1_wait(uint32_t flag) {
    uint32_t start = systick_ms;
    while (!(I2C1->SR1 & flag)) {
        if (systick_ms - start > 10) return 0;
    }
    return 1;
}

int i2c1_fail(void) {
    I2C1->CR1 |= I2C_CR1_STOP;
    I2C1->SR1 = ~I2C_SR1_AF;          /* AF clears when 0 is written */
    return 0;
}

int i2c1_read_burst(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len) {
    I2C1->CR1 |= I2C_CR1_START;
    if (!i2c1_wait(I2C_SR1_SB)) return i2c1_fail();

    I2C1->DR = (addr << 1) | 0;
    if (!i2c1_wait(I2C_SR1_ADDR)) return i2c1_fail();
    (void)I2C1->SR2;

    I2C1->DR = reg;
    if (!i2c1_wait(I2C_SR1_TXE)) return i2c1_fail();

    I2C1->CR1 |= I2C_CR1_START;
    if (!i2c1_wait(I2C_SR1_SB)) return i2c1_fail();

    I2C1->DR = (addr << 1) | 1;
    I2C1->CR1 |= I2C_CR1_ACK;
    if (!i2c1_wait(I2C_SR1_ADDR)) return i2c1_fail();
    (void)I2C1->SR2;

    for (uint8_t i = 0; i < len; i++) {
        if (i == len - 1) {
            I2C1->CR1 &= ~I2C_CR1_ACK;  /* NACK last byte */
            I2C1->CR1 |= I2C_CR1_STOP;
        }
        if (!i2c1_wait(I2C_SR1_RXNE)) return i2c1_fail();
        buf[i] = (uint8_t)I2C1->DR;
    }
    return 1;
}


int i2c1_write_reg(uint8_t addr, uint8_t reg, uint8_t val)
{
    I2C1->CR1 |= I2C_CR1_START;       /* waits by itself while BUSY */
    if (!i2c1_wait(I2C_SR1_SB)) return i2c1_fail();
    I2C1->DR = addr << 1;
    if (!i2c1_wait(I2C_SR1_ADDR)) return i2c1_fail();
    (void)I2C1->SR2;
    I2C1->DR = reg;
    if (!i2c1_wait(I2C_SR1_TXE)) return i2c1_fail();
    I2C1->DR = val;
    if (!i2c1_wait(I2C_SR1_TXE)) return i2c1_fail();
    I2C1->CR1 |= I2C_CR1_STOP;
    return 1;
}



#define BME280_ADDR 0x76



typedef struct {
    uint16_t dig_T1;
    int16_t  dig_T2, dig_T3;
    uint16_t dig_P1;
    int16_t  dig_P2, dig_P3, dig_P4, dig_P5;
    int16_t  dig_P6, dig_P7, dig_P8, dig_P9;
    uint8_t  dig_H1, dig_H3;
    int16_t  dig_H2, dig_H4, dig_H5;
    int8_t   dig_H6;
    int32_t  t_fine;
} bme280_calib_t;


static bme280_calib_t cal;

#define U16(b, i) ((uint16_t)((b)[(i) + 1] << 8 | (b)[i]))

int bme280_init(void) {
    uint8_t buf[26], h[7];

    /* Soft reset, then wait about 50 ms (the sensor needs 2 ms) */
    if (!i2c1_write_reg(BME280_ADDR, 0xE0, 0xB6)) return 0;
    for (volatile int i = 0; i < 500000; i++);

    /* Calibration: 0x88 to 0xA1, and 0xE1 to 0xE7 */
    if (!i2c1_read_burst(BME280_ADDR, 0x88, buf, 26)) return 0;
    if (!i2c1_read_burst(BME280_ADDR, 0xE1, h, 7)) return 0;

    cal.dig_T1 = U16(buf, 0);
    cal.dig_T2 = (int16_t)U16(buf, 2);
    cal.dig_T3 = (int16_t)U16(buf, 4);
    cal.dig_P1 = U16(buf, 6);
    cal.dig_P2 = (int16_t)U16(buf, 8);
    cal.dig_P3 = (int16_t)U16(buf, 10);
    cal.dig_P4 = (int16_t)U16(buf, 12);
    cal.dig_P5 = (int16_t)U16(buf, 14);
    cal.dig_P6 = (int16_t)U16(buf, 16);
    cal.dig_P7 = (int16_t)U16(buf, 18);
    cal.dig_P8 = (int16_t)U16(buf, 20);
    cal.dig_P9 = (int16_t)U16(buf, 22);
    cal.dig_H1 = buf[25];
    cal.dig_H2 = (int16_t)U16(h, 0);
    cal.dig_H3 = h[2];
    cal.dig_H4 = (int16_t)(((int8_t)h[3] * 16) | (h[4] & 0x0F));
    cal.dig_H5 = (int16_t)(((int8_t)h[5] * 16) | (h[4] >> 4));
    cal.dig_H6 = (int8_t)h[6];

    /* Configure: humidity x1, temp x1, pressure x1, normal mode */
    if (!i2c1_write_reg(BME280_ADDR, 0xF2, 0x01)) return 0;  /* ctrl_hum */
        if (!i2c1_write_reg(BME280_ADDR, 0xF4, 0x27)) return 0;  /* ctrl_meas */
            if (!i2c1_write_reg(BME280_ADDR, 0xF5, 0x80)) return 0;  /* config: standby 500 ms */
                return 1;
}

/* Compensation formulas from the BME280 datasheet (integer versions) */
static int32_t bme280_temp(int32_t adc_T) {
    int32_t var1 = ((((adc_T >> 3) - ((int32_t)cal.dig_T1 << 1)))
    * ((int32_t)cal.dig_T2)) >> 11;
    int32_t var2 = (((((adc_T >> 4) - ((int32_t)cal.dig_T1))
    * ((adc_T >> 4) - ((int32_t)cal.dig_T1))) >> 12)
    * ((int32_t)cal.dig_T3)) >> 14;
    cal.t_fine = var1 + var2;
    return (cal.t_fine * 5 + 128) >> 8;              /* Celsius x 100 */
}

static uint32_t bme280_press(int32_t adc_P) {        /* needs t_fine */
    int64_t var1 = (int64_t)cal.t_fine - 128000;
    int64_t var2 = var1 * var1 * cal.dig_P6;
    var2 += (var1 * cal.dig_P5) * 131072;
    var2 += (int64_t)cal.dig_P4 * 34359738368;
    var1 = ((var1 * var1 * cal.dig_P3) >> 8) + ((var1 * cal.dig_P2) * 4096);
    var1 = ((((int64_t)1 << 47) + var1) * cal.dig_P1) >> 33;
    if (var1 == 0) return 0;                         /* avoid dividing by 0 */
        int64_t p = 1048576 - adc_P;
    p = (((p * 2147483648) - var2) * 3125) / var1;
    var1 = ((int64_t)cal.dig_P9 * (p >> 13) * (p >> 13)) >> 25;
    var2 = ((int64_t)cal.dig_P8 * p) >> 19;
    p = ((p + var1 + var2) >> 8) + ((int64_t)cal.dig_P7 << 4);
    return (uint32_t)(p >> 8);                       /* pascals */
}

static uint32_t bme280_hum(int32_t adc_H) {          /* needs t_fine */
    int32_t v = cal.t_fine - 76800;
    v = (((((adc_H << 14) - ((int32_t)cal.dig_H4 << 20) - ((int32_t)cal.dig_H5 * v))
    + 16384) >> 15) * (((((((v * cal.dig_H6) >> 10) * (((v * (int32_t)cal.dig_H3) >> 11)
    + 32768)) >> 10) + 2097152) * cal.dig_H2 + 8192) >> 14));
    v -= (((((v >> 15) * (v >> 15)) >> 7) * (int32_t)cal.dig_H1) >> 4);
    if (v < 0) v = 0;
    if (v > 419430400) v = 419430400;
    return ((uint32_t)(v >> 12) * 10) >> 10;         /* percent x 10 */
}

/* Returns 1 with fresh values, 0 when the sensor did not answer */
int bme280_read(int32_t *temp_c100, uint32_t *press_pa, uint32_t *hum_q10) {
    uint8_t raw[8];
    if (!i2c1_read_burst(BME280_ADDR, 0xF7, raw, 8)) return 0;

    int32_t adc_P = (int32_t)((raw[0] << 12) | (raw[1] << 4) | (raw[2] >> 4));
    int32_t adc_T = (int32_t)((raw[3] << 12) | (raw[4] << 4) | (raw[5] >> 4));
    int32_t adc_H = (int32_t)((raw[6] << 8) | raw[7]);

    *temp_c100 = bme280_temp(adc_T);                 /* first: sets t_fine */
    *press_pa  = bme280_press(adc_P);
    *hum_q10   = bme280_hum(adc_H);
    return 1;
}


static void uart_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN;

    GPIOA->CRH &= ~(0xF << 4) ;
    GPIOA->CRH |=  (0xB << 4) ;

    GPIOA->CRH &= ~(0xF << 8) ;
    GPIOA->CRH |=  (0x4 << 8) ;

    USART1->BRR = 0x271 ;

    USART1->CR1 = USART_CR1_UE | USART_CR1_TE ;
}

static void uart_send_char(char c)
{
    while (!(USART1->SR & USART_SR_TXE));
    USART1->DR = c;
}


static void uart_send_string(const char *str) {
    while (*str) {
        uart_send_char(*str++);
    }
}

volatile uint32_t systick_ms = 0 ;


void SysTick_Handler(void) {
    systick_ms++;
}


void systick_init(void) {
    /* SysTick reload: 72 MHz / 1000 = 72000 ticks per ms */
    SysTick->LOAD = 72000 - 1;
    SysTick->VAL = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
    SysTick_CTRL_TICKINT_Msk |
    SysTick_CTRL_ENABLE_Msk;
}

static void show(uint8_t y, const char *s) {
    oled_string(0, y, s);
    uart_send_string(s);
    uart_send_string("\r\n");
}



void SystemInit(void) { }



int main()
{
    clock_init() ;
    systick_init();
    spi1_init();
    i2c1_init();
    oled_init();
    uart_init();
    int sensor_ok = bme280_init();


    uint16_t brightness = 0 ;
    int8_t direction = 1 ;
    uint32_t step_delay = 2000 ;

    char line[32];
    int32_t temp;
    uint32_t press, hum;


    while( 1 ){
             oled_clear();

             show(0, "STM32 Sensor Hub");

             if (!sensor_ok) sensor_ok = bme280_init();   /* try again */

                 if (sensor_ok && bme280_read(&temp, &press, &hum)) {
                     /* Temperature: sign apart, so -0.50 C does not print as 0.-50 */
                     long t = temp < 0 ? -(long)temp : (long)temp;
                     snprintf(line, sizeof(line), "Temp: %s%ld.%02ld C",
                              temp < 0 ? "-" : "", t / 100, t % 100);
                     show(16, line);

                     /* Pressure */
                     snprintf(line, sizeof(line), "Press: %lu Pa", (unsigned long)press);
                     show(32, line);

                     /* Humidity */
                     snprintf(line, sizeof(line), "Hum: %lu.%lu %%",
                              (unsigned long)(hum / 10), (unsigned long)(hum % 10));
                     show(48, line);
                 } else {
                     sensor_ok = 0;                   /* no numbers: none are known */
                     show(16, "Sensor: no answer");
                 }

                 oled_update();

                 /* 500 ms delay */
                 uint32_t start = systick_ms;
                 while ((systick_ms - start) < 500);
    }


}

