#include "stm32f103xb.h"
#include "../include/stm32f1xx.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>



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

static void servo_pwm_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    GPIOA->CRL &= ~(0xF << 0);
    GPIOA->CRL |=  (0xB << 0);

    TIM2->PSC = 72 - 1;
    TIM2->ARR = 20000 - 1;
    TIM2->CCR1 = 1500;         /* Start at center (90 degrees) */

    /* PWM mode 1 on channel 1, preload enable */
    TIM2->CCMR1 &= ~TIM_CCMR1_OC1M;
    TIM2->CCMR1 |= (0x6 << 4);
    TIM2->CCMR1 |= TIM_CCMR1_OC1PE;

    TIM2->CCER |= TIM_CCER_CC1E;  /* Enable channel 1 output */
    TIM2->CR1 |= TIM_CR1_ARPE;    /* Auto-reload preload */
    TIM2->EGR |= TIM_EGR_UG;      /* Force update to load preload values */
    TIM2->CR1 |= TIM_CR1_CEN;     /* Start timer */
}

static void  servo_set_angle( uint16_t angle_degrees )
{
    if( angle_degrees > 180 ) angle_degrees = 180 ;

    uint16_t pulse_us = 500 + (angle_degrees * 2000) / 180 ;
    TIM2->CCR1 = pulse_us ;
}


static void encoder_hw_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

    GPIOA->CRL &= ~((0xF << 24) | (0xF << 28)) ;
    GPIOA->CRL |=  ((0x4 << 24) | (0x4 << 28)) ;

    TIM3->SMCR &= ~TIM_SMCR_SMS;
    TIM3->SMCR |= TIM_SMCR_SMS_0 | TIM_SMCR_SMS_1;  /* Encoder mode 3 */

    TIM3->CCMR1 &= ~(TIM_CCMR1_CC1S | TIM_CCMR1_CC2S);
    TIM3->CCMR1 |= TIM_CCMR1_CC1S_0 | TIM_CCMR1_CC2S_0;

    TIM3->CCMR1 |= (0x3 << 4) | (0x3 << 12);

    TIM3->ARR = 0xFFFF;

    TIM3->CNT = 32768;

    TIM3->CR1 |= TIM_CR1_CEN;
}


static int16_t encoder_hw_read(void) {
    return (int16_t)(TIM3->CNT - 32768);
}


volatile uint32_t period_ticks = 0;       /* 0 = not known */
volatile uint32_t last_capture_ms = 0;
static uint16_t last_capture;
static uint8_t have_last = 0;


static void input_capture_init(void) {
    /* TIM4 CH1 on PB6 as input capture */
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;

    /* PB6 as input floating */
    GPIOB->CRL &= ~(0xF << 24);
    GPIOB->CRL |=  (0x4 << 24);

    /* TIM4 prescaler: 72 MHz / 72 = 1 MHz (1 us resolution) */
    TIM4->PSC = 72 - 1;
    TIM4->ARR = 0xFFFF;

    /* CC1 as input, mapped to TI1, rising edge, no filter */
    TIM4->CCMR1 &= ~TIM_CCMR1_CC1S;
    TIM4->CCMR1 |= TIM_CCMR1_CC1S_0;    /* IC1 mapped to TI1 */

    TIM4->CCER &= ~TIM_CCER_CC1P;        /* Rising edge */
    TIM4->CCER |= TIM_CCER_CC1E;         /* Enable capture */

    /* Enable capture interrupt */
    TIM4->DIER |= TIM_DIER_CC1IE;
    NVIC_EnableIRQ(TIM4_IRQn);

    TIM4->CR1 |= TIM_CR1_CEN;
}

static void TIM4_IRQHandler(void) {
    if (TIM4->SR & TIM_SR_CC1IF) {
        uint16_t now = TIM4->CCR1;        /* reading CCR1 also clears CC1IF */
        uint32_t gap_ms = systick_ms - last_capture_ms;

        if (have_last && gap_ms < 60) {
            period_ticks = (uint16_t)(now - last_capture);  /* 16-bit counter wraps */
        } else {
            period_ticks = 0;             /* first edge, or too long to measure */
        }
        last_capture = now;
        last_capture_ms = systick_ms;
        have_last = 1;
    }
}

/* Period in microseconds; 0 when no edge came in the last 60 ms */
static uint32_t period_us(void) {
    if (systick_ms - last_capture_ms >= 60) return 0;
    return period_ticks;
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
    uart_init() ;
    servo_pwm_init() ;
    encoder_hw_init() ;


    /* PB5 as input pull-up for encoder button */
    RCC->APB2ENR |= RCC_APB2ENR_IOPBEN;
    GPIOB->CRL &= ~(0xF << 20);
    GPIOB->CRL |=  (0x8 << 20);
    GPIOB->ODR |=  (1 << 5);

    int16_t last_encoder = 0;
    uint16_t servo_angle = 90;  /* Start centered */
    uint8_t was_pressed = 0;
    uint32_t button_change_ms = 0;
    char buf[32];

    uart_send_string("Servo Pan Controller Ready\r\n");
    uart_send_string("Rotate encoder to pan, press to center.\r\n\r\n");


    while( 1 ){
        int16_t enc_pos = encoder_hw_read();
        int16_t delta = enc_pos - last_encoder;

        if (delta != 0) {
            last_encoder = enc_pos;

            int16_t new_angle = (int16_t)servo_angle + (delta * 2);
            if (new_angle < 0) new_angle = 0;
            if (new_angle > 180) new_angle = 180;
            servo_angle = (uint16_t)new_angle;

            servo_set_angle(servo_angle);

            /* Print status */
            uart_send_string("Angle: ");
            itoa_simple(servo_angle, buf);
            uart_send_string(buf);
            uart_send_string(" deg  |  Pulse: ");
            itoa_simple(500 + (servo_angle * 2000) / 180, buf);
            uart_send_string(buf);
            uart_send_string(" us  |  Encoder: ");
            itoa_simple(enc_pos, buf);
            uart_send_string(buf);
            uart_send_string("\r\n");
        }

        uint8_t pressed = !(GPIOB->IDR & (1 << 5));
        if (pressed != was_pressed && (systick_ms - button_change_ms) > 50) {
            was_pressed = pressed;
            button_change_ms = systick_ms;
            if (pressed) {
                servo_angle = 90;
                servo_set_angle(90);
                uart_send_string(">> Centered at 90 degrees\r\n");
            }
        }

    }


}

