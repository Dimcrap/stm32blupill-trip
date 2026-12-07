#include "stm32f103xb.h"
#include "../include/stm32f1xx.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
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


void nvic_config(void) {
    /* Use priority group 2: 4 preemption levels, 4 sub-priority levels */
    NVIC_SetPriorityGrouping(5);  /* 5 means group 2 on Cortex-M3 */

    /* DMA1 Channel 5 (USART1 RX): high priority */
    NVIC_SetPriority(DMA1_Channel5_IRQn, NVIC_EncodePriority(5, 1, 0));
    NVIC_EnableIRQ(DMA1_Channel5_IRQn);

    /* DMA1 Channel 4 (USART1 TX): medium priority */
    NVIC_SetPriority(DMA1_Channel4_IRQn, NVIC_EncodePriority(5, 2, 0));
    NVIC_EnableIRQ(DMA1_Channel4_IRQn);

    /* USART1 (idle line detection): high priority */
    NVIC_SetPriority(USART1_IRQn, NVIC_EncodePriority(5, 1, 1));
    NVIC_EnableIRQ(USART1_IRQn);
}

#define RX_BUF_SIZE 256

uint8_t rx_dma_buf[RX_BUF_SIZE];
volatile uint16_t rx_read_pos = 0;

void uart_dma_rx_init(void) {
    /* Enable DMA1 clock */
    RCC->AHBENR |= RCC_AHBENR_DMA1EN;

    /* Configure DMA1 Channel 5 for USART1 RX */
    DMA1_Channel5->CCR = 0;  /* Disable channel first */

    DMA1_Channel5->CPAR = (uint32_t)&USART1->DR;   /* Source: USART data reg */
    DMA1_Channel5->CMAR = (uint32_t)rx_dma_buf;     /* Destination: RAM buffer */
    DMA1_Channel5->CNDTR = RX_BUF_SIZE;

    DMA1_Channel5->CCR = DMA_CCR_MINC     /* Memory increment */
    | DMA_CCR_CIRC     /* Circular mode */
    | DMA_CCR_TCIE     /* Transfer complete interrupt */
    | DMA_CCR_HTIE;    /* Half transfer interrupt */

    DMA1_Channel5->CCR |= DMA_CCR_EN;     /* Enable channel */

    /* Enable USART1 DMA receiver */
    USART1->CR3 |= USART_CR3_DMAR;

    /* Enable the receiver (uart_init() from the menu program enabled TX only)
     * and the USART1 IDLE line interrupt */
    USART1->CR1 |= USART_CR1_RE | USART_CR1_IDLEIE;
}


uint16_t uart_dma_available(void) {
    uint16_t write_pos = RX_BUF_SIZE - DMA1_Channel5->CNDTR;
    if (write_pos >= rx_read_pos) {
        return write_pos - rx_read_pos;
    } else {
        return RX_BUF_SIZE - rx_read_pos + write_pos;
    }
}

uint8_t uart_dma_read_byte(void) {
    uint8_t byte = rx_dma_buf[rx_read_pos];
    rx_read_pos = (rx_read_pos + 1) % RX_BUF_SIZE;
    return byte;
}

/* Returns the length of a complete line, or 0 while the line is still
 * arriving. Call it with the same dest each time: the part received so
 * far stays there. Characters past max_len - 1 are dropped. */
uint16_t uart_dma_read_line(char *dest, uint16_t max_len) {
    static uint16_t count = 0;
    while (uart_dma_available() > 0) {
        char c = (char)uart_dma_read_byte();
        if (c == '\n' || c == '\r') {
            if (count == 0) continue;  /* Skip empty lines */
                dest[count] = '\0';        /* End of line */
                uint16_t len = count;
            count = 0;
            return len;
        }
        if (count < max_len - 1) dest[count++] = c;
    }
    return 0;
}


volatile uint8_t rx_data_ready = 0;

void USART1_IRQHandler(void) {
    if (USART1->SR & USART_SR_IDLE) {
        /* Clear idle flag by reading SR then DR */
        (void)USART1->SR;
        (void)USART1->DR;

        rx_data_ready = 1;
    }
}

void DMA1_Channel5_IRQHandler(void) {
    if (DMA1->ISR & DMA_ISR_TCIF5) {
        DMA1->IFCR = DMA_IFCR_CTCIF5;
        /* Buffer wrapped around; data is still valid in circular mode */
    }
    if (DMA1->ISR & DMA_ISR_HTIF5) {
        DMA1->IFCR = DMA_IFCR_CHTIF5;
        /* Half buffer filled; useful for double-buffer processing */
    }
}

volatile uint8_t tx_busy = 0;

void uart_dma_tx_init(void) {
    /* Enable DMA1 clock (harmless if it is already on) */
    RCC->AHBENR |= RCC_AHBENR_DMA1EN;

    /* DMA1 Channel 4 for USART1 TX */
    DMA1_Channel4->CCR = 0;

    DMA1_Channel4->CPAR = (uint32_t)&USART1->DR;
    DMA1_Channel4->CCR = DMA_CCR_MINC       /* Memory increment */
    | DMA_CCR_DIR        /* Read from memory */
    | DMA_CCR_TCIE;      /* Transfer complete interrupt */

    /* Enable USART1 DMA transmitter */
    USART1->CR3 |= USART_CR3_DMAT;
}

void uart_dma_send(const char *data, uint16_t len) {
    /* Wait for previous transfer to complete */
    while (tx_busy);

    tx_busy = 1;
    DMA1_Channel4->CCR &= ~DMA_CCR_EN;
    DMA1_Channel4->CMAR = (uint32_t)data;
    DMA1_Channel4->CNDTR = len;
    DMA1_Channel4->CCR |= DMA_CCR_EN;
}

void DMA1_Channel4_IRQHandler(void) {
    if (DMA1->ISR & DMA_ISR_TCIF4) {
        DMA1->IFCR = DMA_IFCR_CTCIF4;
        DMA1_Channel4->CCR &= ~DMA_CCR_EN;
        tx_busy = 0;
    }
}


/* Simple string comparison for first N characters */
static int starts_with(const char *str, const char *prefix) {
    return strncmp(str, prefix, strlen(prefix)) == 0;
}

/* Parse integer from string, return pointer to next character */
static const char *parse_int(const char *s, int32_t *out) {
    int32_t val = 0;
    int neg = 0;
    while (*s == ' ') s++;
    if (*s == '-') { neg = 1; s++; }
    while (*s >= '0' && *s <= '9') {
        val = val * 10 + (*s - '0');
        s++;
    }
    *out = neg ? -val : val;
    return s;
}

static char tx_buf[512];  /* Transmit buffer for DMA */

void cmd_help(void) {
    const char *msg =
    "\r\n=== STM32 Command Shell ===\r\n"
    "Commands:\r\n"
    "  help              Show this help\r\n"
    "  pwm <ch> <duty>   Set TIM2 channel PWM (0-100%)\r\n"
    "  read <port><pin>  Read GPIO pin (e.g., read A5)\r\n"
    "  dump RCC          Dump the RCC registers\r\n"
    "  reset             Software reset\r\n\r\n";
    uart_dma_send(msg, strlen(msg));
}

void cmd_pwm(const char *args) {
    int32_t channel, duty;
    args = parse_int(args, &channel);
    args = parse_int(args, &duty);

    if (channel < 1 || channel > 4 || duty < 0 || duty > 100) {
        const char *err = "Error: pwm <1-4> <0-100>\r\n";
        uart_dma_send(err, strlen(err));
        return;
    }

    uint16_t ccr_val = (uint16_t)((TIM2->ARR + 1) * duty / 100);

    switch (channel) {
        case 1: TIM2->CCR1 = ccr_val; break;
        case 2: TIM2->CCR2 = ccr_val; break;
        case 3: TIM2->CCR3 = ccr_val; break;
        case 4: TIM2->CCR4 = ccr_val; break;
    }

    int len = snprintf(tx_buf, sizeof(tx_buf),
                       "PWM CH%ld set to %ld%% (CCR=%u)\r\n",
                       (long)channel, (long)duty, ccr_val);
    uart_dma_send(tx_buf, len);
}

void cmd_read_pin(const char *args) {
    while (*args == ' ') args++;

    char port_letter = *args++;
    int32_t pin;
    parse_int(args, &pin);

    /* Switch the port clock on too: a port without a clock reads 0 */
    GPIO_TypeDef *port = NULL;
    switch (port_letter) {
        case 'A': case 'a': port = GPIOA; RCC->APB2ENR |= RCC_APB2ENR_IOPAEN; break;
        case 'B': case 'b': port = GPIOB; RCC->APB2ENR |= RCC_APB2ENR_IOPBEN; break;
        case 'C': case 'c': port = GPIOC; RCC->APB2ENR |= RCC_APB2ENR_IOPCEN; break;
    }

    if (!port || pin < 0 || pin > 15) {
        const char *err = "Error: read <A-C><0-15>\r\n";
        uart_dma_send(err, strlen(err));
        return;
    }

    uint8_t state = (port->IDR >> pin) & 1;
    int len = snprintf(tx_buf, sizeof(tx_buf),
                       "P%c%ld = %d\r\n", port_letter, (long)pin, state);
    uart_dma_send(tx_buf, len);
}

void cmd_dump_rcc(void) {
    int len = snprintf(tx_buf, sizeof(tx_buf),
                       "RCC Registers:\r\n"
                       "  CR     = 0x%08lX\r\n"
                       "  CFGR   = 0x%08lX\r\n"
                       "  APB2ENR= 0x%08lX\r\n"
                       "  APB1ENR= 0x%08lX\r\n"
                       "  AHBENR = 0x%08lX\r\n",
                       (unsigned long)RCC->CR,
                       (unsigned long)RCC->CFGR,
                       (unsigned long)RCC->APB2ENR,
                       (unsigned long)RCC->APB1ENR,
                       (unsigned long)RCC->AHBENR);
    uart_dma_send(tx_buf, len);
}

void process_command(const char *cmd) {
    if (starts_with(cmd, "help")) {
        cmd_help();
    } else if (starts_with(cmd, "pwm")) {
        cmd_pwm(cmd + 3);
    } else if (starts_with(cmd, "read")) {
        cmd_read_pin(cmd + 4);
    } else if (starts_with(cmd, "dump RCC") || starts_with(cmd, "dump rcc")) {
        cmd_dump_rcc();
    } else if (starts_with(cmd, "reset")) {
        NVIC_SystemReset();
    } else {
        const char *err = "Unknown command. Type 'help' for list.\r\n";
        uart_dma_send(err, strlen(err));
    }
}





static void itoa_simple(int32_t val, char *buf) {
    if (val < 0) { *buf++ = '-'; val = -val; }
    char tmp[12];
    int i = 0;
    do { tmp[i++] = '0' + (val % 10); val /= 10; } while (val);
    while (i > 0) *buf++ = tmp[--i];
    *buf = '\0';
}


void SystemInit(void) { }


int main()
{
    clock_init() ;
    systick_init() ;
    nvic_config() ;
    uart_init();

    uart_dma_rx_init();
    uart_dma_tx_init();

    //servo

    cmd_help();

    char cmd_buf[128] ;

    while (1) {
        if (rx_data_ready) {
            rx_data_ready = 0;

            /* Read all available lines */
            while (uart_dma_available() > 0) {
                uint16_t len = uart_dma_read_line(cmd_buf, sizeof(cmd_buf));
                if (len > 0) {
                    /* Do not overwrite tx_buf while DMA is still sending it */
                    while (tx_busy);

                    /* Echo the command */
                    int echo_len = snprintf(tx_buf, sizeof(tx_buf),
                                            "> %s\r\n", cmd_buf);
                    uart_dma_send(tx_buf, echo_len);

                    /* Wait for echo to finish before processing */
                    while (tx_busy);

                    process_command(cmd_buf);
                }
            }
        }

        /* CPU is free for other tasks here */
        __WFI();  /* Wait for interrupt (low power idle) */
    }

}

