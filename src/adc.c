/******************************************************************************
 *
 * Module: ADC
 *
 * File Name: adc.c
 *
 * Description: Source file for the ATmega16 ADC driver (Adjusted for 1MHz)
 *
 *******************************************************************************/

#include "avr/io.h" /* To use the ADC Registers */
#include "adc.h"
#include "common_macros.h" /* To use the macros like SET_BIT */

/*******************************************************************************
 *                      Functions Definitions                                  *
 *******************************************************************************/

void ADC_init(void)
{
	/* ADMUX Register Bits Description:
	 * REFS1:0 = 01 to choose AVCC = 5v as reference voltage
	 * ADLAR   = 0 right adjusted
	 * MUX4:0  = 00000 to choose channel 0 as initialization
	 */
	ADMUX = (1<<REFS0);

	/* ADCSRA Register Bits Description:
	 * ADEN    = 1 Enable ADC
	 * ADIE    = 0 Disable ADC Interrupt
	 * ADATE   = 0 Disable Auto Trigger
	 *
	 * ADPS2:0 = 011 → prescaler = 8
	 * ADC Clock = F_CPU / 8 = 1MHz / 8 = 125KHz
	 * ✔ Correct range (50–200 KHz)
	 */
	ADCSRA = (1<<ADEN) | (1<<ADPS1) | (1<<ADPS0);
}

uint16 ADC_readChannel(uint8 channel_num)
{
	channel_num &= 0x07; /* Input channel number must be from 0 --> 7 */

	ADMUX &= 0xE0; /* Clear MUX4:0 bits */
	ADMUX |= channel_num; /* Set required channel */

	SET_BIT(ADCSRA, ADSC); /* Start conversion */

	while(BIT_IS_CLEAR(ADCSRA, ADIF)); /* Wait until conversion complete */

	SET_BIT(ADCSRA, ADIF); /* Clear ADIF flag */

	return ADC; /* Return 10-bit result */
}