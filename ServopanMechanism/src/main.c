#include "stm32f103xb.h"
#include "../include/stm32f1xx.h"
#include <stdint.h>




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


static servo_set_angle( uint16_t angle_degrees )
{
    if( angle_degrees > 180 ) angle_degrees = 180 ;

    uint16_t pulse_us = 500 + (angle_degrees * 2000) / 180 ;
    TIM2->CCR1 = pulse_us ;
}


static void encoder_hw_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

    GPIOA->CRL &= ~((0xF << 24) | (0xF << 28));
    GPIOA->CRL |=  ((0x4 << 24) | (0x4 << 28));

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


void SystemInit(void) { }



int main()
{
    clock_init() ;
    pwm_init() ;

    uint16_t brightness = 0 ;
    int8_t direction = 1 ;
    uint32_t step_delay = 2000 ;


    while( 1 ){
            TIM2-> CCR1 = brightness ;

            brightness += direction ;
            if( brightness >= 999 )
                direction = -1 ;
            else if ( brightness == 0 )
                direction = 1 ;


            for( volatile uint32_t i = 0 ; i < step_delay ; i++ );
    }


}

