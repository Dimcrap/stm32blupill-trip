

/* --- Register definitions (STM32F103, RM0008) --- */
/*
 # de*fine RCC_APB2ENR  (*(volatile uint32_t *)0x40021018)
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
 }*/
