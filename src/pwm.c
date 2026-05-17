/******************************************************************************
 *
 * Module: PWM
 *
 * File Name: pwm.c
 *
 * Description: Source file for the ATmega16/ATmega32 PWM driver
 *
 *******************************************************************************/

#include "pwm.h"
#include <avr/io.h>

void PWM_Timer0_Start(uint8 duty_cycle)
{
	if (duty_cycle > 100)
	{
		duty_cycle = 100;
	}

	TCNT0 = 0;

	/* Convert 0-100% to 0-255 */
	OCR0 = (uint8)(((uint16)duty_cycle * 255) / 100);

	/* PB3 / OC0 output */
	DDRB |= (1 << PB3);

	/*
	 * Fast PWM
	 * Non-inverting mode
	 * Prescaler = 8
	 * F_PWM = 1MHz / (8 * 256) = 488 Hz
	 */
	TCCR0 = (1 << WGM00) | (1 << WGM01) |
	        (1 << COM01) |
	        (1 << CS01);
}