#include "stm32f103xb.h"
#include "../include/stm32f1xx.h"
#include <stdint.h>




void SystemInit(void) { }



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


typedef struct {
    int16_t position;
    uint8_t last_clk;
    uint8_t button_pressed;
    uint32_t last_button_time;
} encoder_t;



void encoder_init(encoder_t *enc) {
     RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;

     GPIOB->CRL &= ~(0xFFF << 20);
     GPIOB->CRL |=  (0x888 << 20);      /* Input with pull-up/pull-down */
     GPIOB->ODR |=  (1 << 5) | (1 << 6) | (1 << 7);  /* Select pull-up */

     enc->position = 0;
     enc->last_clk = (GPIOB->IDR >> 6) & 1;
     enc->button_pressed = 0;
     enc->last_button_time = 0;

}


void encoder_update(encoder_t *enc, uint32_t tick_ms) {
    uint8_t clk = (GPIOB->IDR >> 6) & 1;
    uint8_t dt  = (GPIOB->IDR >> 7) & 1;
    uint8_t sw  = (GPIOB->IDR >> 5) & 1;

    if ( enc->last_clk == 1 && clk == 0 ) {
        if (dt == 1) {
            enc->position++;    /* Clockwise */
        } else {
            enc->position--;    /* Counterclockwise */
        }
    }

    enc->last_clk = clk;

    /* Button with 50ms debounce */
    if (sw == 0 && (tick_ms - enc->last_button_time) > 50) {
        enc->button_pressed = 1;
        enc->last_button_time = tick_ms;
    }


}

void uart_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_USART1EN;

    GPIOA->CRH &= ~(0xF << 4);
    GPIOA->CRH |=  (0xB << 4);

    GPIOA->CRH &= ~(0xF << 8);
    GPIOA->CRH |=  (0x4 << 8);

    USART1->BRR = 0x271;

    USART1->CR1 = USART_CR1_UE | USART_CR1_TE;
}

void uart_send_char(char c)
{
    while (!(USART1->SR & USART_SR_TXE));
    USART1->DR = c;
}


void uart_send_string(const char *str) {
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


#define MENU_ITEMS 5

const char *menu_labels[MENU_ITEMS] = {
    "1. LED Brightness",
    "2. Blink Speed",
    "3. Serial Baud Rate",
    "4. Clock Info",
    "5. Reset Settings"
};

void menu_display(int16_t selected) {
    /* ANSI escape: clear screen and move cursor home */
    uart_send_string("\033[2J\033[H");
    uart_send_string("=== STM32 Settings Menu ===\r\n\r\n");

    for (int i = 0; i < MENU_ITEMS; i++) {
        if (i == selected) {
            uart_send_string("  > ");   /* Highlight selected */
        } else {
            uart_send_string("    ");
        }
        uart_send_string(menu_labels[i]);
        uart_send_string("\r\n");
    }

    uart_send_string("\r\nRotate to navigate, press to select.\r\n");
}


int main()
{
    clock_init() ;
    systick_init() ;
    uart_init() ;

    encoder_t enc ;
    encoder_init( &enc ) ;

    int16_t last_position = 0;
    int16_t menu_index = 0;

    menu_display( menu_index );

    while(1)
    {
        encoder_update( &enc , systick_ms );

        if (enc.position != last_position) {
            int16_t delta = enc.position - last_position;
            last_position = enc.position;

            menu_index = ((menu_index + delta) % MENU_ITEMS + MENU_ITEMS) % MENU_ITEMS;

            menu_display(menu_index);
    }

    if (enc.button_pressed) {
        enc.button_pressed = 0;
        uart_send_string("\r\nSelected: ");
        uart_send_string(menu_labels[menu_index]);
        uart_send_string("\r\n");

        /* Add action handlers here */
        for (volatile uint32_t i = 0; i < 500000; i++);
        menu_display(menu_index);
    }

    }
}
