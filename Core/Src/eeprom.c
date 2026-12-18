#include "eeprom.h"

#define EEPROM_DEVICE_ADDR 0x54 //0b1010(A2)(A1)(A0)
#define EEPROM_FAST_TIMING 0x0040131C

/**
 * @brief Initialize the EEPROM for I2C communication.
 *
 * A2: 1 | A1: 0 | A0: 0
 * PB8 = SCL
 * PB9 = SDA
 */
void EEPROM_init(void) 
{
    //enable clocks
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_I2C1EN;

    //I2C1 clock source PCLK1 (24 MHz)
    RCC->CCIPR &= ~RCC_CCIPR_I2C1SEL;

    //Set alternate function mode
    GPIOB->MODER &= ~(GPIO_MODER_MODE8_Msk | GPIO_MODER_MODE9_Msk);
    GPIOB->MODER |= (GPIO_MODER_MODE8_1 | GPIO_MODER_MODE9_1);

    //Set AF4 (I2C1)
    GPIOB->AFR[1] &= ~(GPIO_AFRH_AFSEL8_Msk | GPIO_AFRH_AFSEL9_Msk);
    GPIOB->AFR[1] |= ((4U << GPIO_AFRH_AFSEL8_Pos) | (4U << GPIO_AFRH_AFSEL9_Pos));

    GPIOB->OTYPER |= GPIO_OTYPER_OT8 | GPIO_OTYPER_OT9; //Set open-drain

    //no pull-ups; external pull-ups provided
    GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPD8_Msk | GPIO_PUPDR_PUPD9_Msk);

    //fast mode (400kHz) with 24MHz SYSCLK (from CubeMX)
    I2C1->TIMINGR = EEPROM_FAST_TIMING;

    I2C1->CR1 |= I2C_CR1_PE; // Enable peripheral
}

/**
 * @brief Read a byte from the EEPROM.
 * @param address The address to read from.
 * @return The value at the specified address.
 */
uint8_t EEPROM_read(uint16_t address)
{
    if (address > 0x7FFF) return 0; //invalid address

    while (I2C1->ISR & I2C_ISR_BUSY) {} //ensure not busy

    //clear flags
    I2C1->ICR = I2C_ICR_STOPCF |
                I2C_ICR_NACKCF |
                I2C_ICR_BERRCF |
                I2C_ICR_ARLOCF |
                I2C_ICR_OVRCF;

    I2C1->CR2 = ((EEPROM_DEVICE_ADDR << 1) | //set device address
                 (2U << I2C_CR2_NBYTES_Pos) | //number of bytes to send
                 I2C_CR2_START);

    uint8_t send[2];
    send[0] = (address >> 8) & 0xFF;
    send[1] = address & 0xFF;

    for (uint8_t i = 0; i < sizeof(send); i++) {
        while ((I2C1->ISR & I2C_ISR_TXIS) == 0) {} //wait for TXDR to clear
        I2C1->TXDR = send[i]; //send next byte
    }

    while ((I2C1->ISR & I2C_ISR_TC) == 0) {} //wait for transfer complete

    I2C1->CR2 = ((EEPROM_DEVICE_ADDR << 1) | //set device address
                 (1U << I2C_CR2_NBYTES_Pos) | //number of bytes to read
                 I2C_CR2_RD_WRN | //read 
                 I2C_CR2_AUTOEND |
                 I2C_CR2_START);

    while ((I2C1->ISR & I2C_ISR_RXNE) == 0) {} //wait for RXDR to fill

    uint8_t data = I2C1->RXDR;

    while ((I2C1->ISR & I2C_ISR_STOPF) == 0) {} //wait for stop
    I2C1->ICR = I2C_ICR_STOPCF; //clear stop flag

    return data;
}

/**
 * @brief Write a byte to the EEPROM.
 * @param address The address to write to.
 * @param data The data to write.
 */
void EEPROM_write(uint16_t address, uint8_t data)
{
    if (address > 0x7FFF) return; //invalid address

    while (I2C1->ISR & I2C_ISR_BUSY) {} //ensure not busy

    //clear flags
    I2C1->ICR = I2C_ICR_STOPCF |
                I2C_ICR_NACKCF |
                I2C_ICR_BERRCF |
                I2C_ICR_ARLOCF |
                I2C_ICR_OVRCF;

    I2C1->CR2 = ((EEPROM_DEVICE_ADDR << 1) | //set device address
                 (3U << I2C_CR2_NBYTES_Pos) | //number of bytes to send
                 I2C_CR2_AUTOEND |
                 I2C_CR2_START);

    uint8_t send[3];
    send[0] = (address >> 8) & 0xFF;
    send[1] = address & 0xFF;
    send[2] = data;

    for (uint8_t i = 0; i < sizeof(send); i++) {
        while ((I2C1->ISR & I2C_ISR_TXIS) == 0) {} //wait for TXDR to clear
        I2C1->TXDR = send[i]; //send next byte
    }

    while ((I2C1->ISR & I2C_ISR_STOPF) == 0) {} //wait for stop
    I2C1->ICR = I2C_ICR_STOPCF; //clear stop flag
}