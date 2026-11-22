#include "stm32f103xb.h"
//#include <cstdint>
#include "../include/stm32f1xx.h"
#include <stdint.h>



/* --- Register definitions (STM32F103, RM0008) --- */
#define RCC_APB2ENR  (*(volatile uint32_t *)0x40021018)
#define GPIOA_CRL    (*(volatile uint32_t *)0x40010800)
#define GPIOA_ODR    (*(volatile uint32_t *)0x4001080C)

#define RCC_IOPAEN   (1u << 2)   /* GPIOA clock enable bit */

static void delay(volatile uint32_t n)
{
    while (n--) __asm__("nop");
}

void SystemInit(void) { }


int main(void)
{
    /* 1. Enable GPIOA clock — MUST be first, or writes to GPIOA are ignored */
    RCC_APB2ENR |= RCC_IOPAEN;

    /* 2. Configure PA3 as output push-pull, 2 MHz.
     *    CRL handles pins 0..7; each pin gets 4 bits: [MODE(2) CNF(2)]
     *    PA3 = bits [15:12]
     *    MODE = 0b10 -> output, 2 MHz
     *    CNF  = 0b00 -> push-pull
     *    => nibble = 0x2
     */
    GPIOA_CRL &= ~(0xFu << 12);          /* clear PA3's 4 bits   */
    GPIOA_CRL |=  (0x2u << 12);          /* PA3 = output PP 2MHz */

    /* 3. Set PA3 high (write 1 to ODR bit 3) */
    GPIOA_ODR |= (1u << 3);

    /* 4. Sit here forever — LED stays on */
    for (;;) {
        /* optionally blink:
         *   GPIOA_ODR ^= (1u << 3);
         *   delay(500000);
         */
    }
}


/*
static void clock_init(void)
{
    RCC -> CR |= RCC_CR_HSEON ;
    while( !(RCC-> CR & RCC_CR_HSERDY)) ;

    FLASH -> ACR |= FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2 ;

    RCC->CFGR |= RCC_CFGR_PLLSRC;
    RCC->CFGR |= RCC_CFGR_PLLMULL9;

    RCC->CFGR |= RCC_CFGR_PPRE1_DIV2;

    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY));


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
    TIM2->CCER |= TIM_CCER_CC1E;
    TIM2->CR1 |= TIM_CR1_CEN;
}


void SystemInit(void) { }


int main()
{
    clock_init() ;
    pwm_init() ;

    uint16_t brightness = 0 ;
    int8_t direction = 1 ;
    uint32_t step_delay = 200 ;

    GPIOA->CRL &= ~(0xF << 3);
    GPIOA->CRL |= (0xB << 3);
    while( 1 ){
            //TIM2-> CCR1 = brightness ;

            brightness += direction ;
            if( brightness >= 999 )
                direction = -1 ;
            else if ( brightness == 0 )
                direction = 1 ;


            for( volatile uint32_t i = 0 ; i < step_delay ; i++ );
    }


}
*/
