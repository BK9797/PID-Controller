#define F_CPU 1000000UL

#include <avr/io.h>
#include <util/delay.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "std_types.h"
#include "adc.h"
#include "dc_motor.h"

/* ADC Channels */
#define POT_CHANNEL       0   /* PA0 / ADC0 */
#define FEEDBACK_CHANNEL  1   /* PA1 / ADC1 */

#define SAMPLE_TIME_MS 100
#define UART_BAUD 4800UL
#define UART_UBRR_VALUE ((F_CPU / (16UL * UART_BAUD)) - 1UL)

/* Runtime PID constants - can be changed from UART monitor */
float Kp = 1.2;
float Ki = 0.3;
float Kd = 0.05;

float error = 0;
float previous_error = 0;
float integral = 0;
float derivative = 0;
float output = 0;

static void UART_init(void)
{
	uint16 ubrr = (uint16)UART_UBRR_VALUE;

	UBRRH = (uint8)(ubrr >> 8);
	UBRRL = (uint8)ubrr;

	UCSRB = (1 << RXEN) | (1 << TXEN);
	UCSRC = (1 << URSEL) | (1 << UCSZ0) | (1 << UCSZ1); /* 8 data bits, no parity, 1 stop bit */
}

static uint8 UART_available(void)
{
	return (UCSRA & (1 << RXC));
}

static char UART_receive(void)
{
	while (!(UCSRA & (1 << RXC))) {}
	return UDR;
}

static void UART_sendChar(char data)
{
	while (!(UCSRA & (1 << UDRE))) {}
	UDR = data;
}

static void UART_sendString(const char *str)
{
	while (*str)
	{
		UART_sendChar(*str++);
	}
}

static void UART_sendInt(int32_t value)
{
	char buffer[16];
	ltoa(value, buffer, 10);
	UART_sendString(buffer);
}

static void UART_sendFloat2(float value)
{
	int32_t scaled;

	if (value < 0)
	{
		UART_sendChar('-');
		value = -value;
	}

	scaled = (int32_t)((value * 100.0) + 0.5);
	UART_sendInt(scaled / 100);
	UART_sendChar('.');
	if ((scaled % 100) < 10)
	{
		UART_sendChar('0');
	}
	UART_sendInt(scaled % 100);
}

static void UART_sendFloat4(float value)
{
	int32_t scaled;

	if (value < 0)
	{
		UART_sendChar('-');
		value = -value;
	}

	scaled = (int32_t)((value * 10000.0) + 0.5);
	UART_sendInt(scaled / 10000);
	UART_sendChar('.');
	if ((scaled % 10000) < 1000) UART_sendChar('0');
	if ((scaled % 10000) < 100) UART_sendChar('0');
	if ((scaled % 10000) < 10) UART_sendChar('0');
	UART_sendInt(scaled % 10000);
}

static void UART_printHelp(void)
{
	UART_sendString("\r\nPAUSED - telemetry stopped. Enter PID values, then press J to continue.\r\n");
	UART_sendString("Examples:\r\n");
	UART_sendString("P0.20 <Enter>\r\n");
	UART_sendString("I0.01 <Enter>\r\n");
	UART_sendString("D0.05 <Enter>\r\n");
	UART_sendString("J = resume\r\n\r\n");
}

static void UART_printPID(void)
{
	UART_sendString("PID: Kp=");
	UART_sendFloat4(Kp);
	UART_sendString(" Ki=");
	UART_sendFloat4(Ki);
	UART_sendString(" Kd=");
	UART_sendFloat4(Kd);
	UART_sendString("\r\n");
}

static void set_pid_value(char parameter, float value)
{
	if ((parameter == 'P') || (parameter == 'p'))
	{
		Kp = value;
		UART_sendString("Kp updated: ");
		UART_sendFloat4(Kp);
		UART_sendString("\r\n");
	}
	else if ((parameter == 'I') || (parameter == 'i'))
	{
		Ki = value;
		UART_sendString("Ki updated: ");
		UART_sendFloat4(Ki);
		UART_sendString("\r\n");
	}
	else if ((parameter == 'D') || (parameter == 'd'))
	{
		Kd = value;
		UART_sendString("Kd updated: ");
		UART_sendFloat4(Kd);
		UART_sendString("\r\n");
	}
	else
	{
		UART_sendString("Unknown parameter. Use P, I, or D.\r\n");
	}
}

static void handle_pid_edit_mode(void)
{
	char line[20];
	uint8 index = 0;
	char c;

	UART_printHelp();
	UART_printPID();

	while (1)
	{
		c = UART_receive();

		if ((c == 'J') || (c == 'j'))
		{
			UART_sendString("Resuming program...\r\n");
			return;
		}

		/* Echo typed characters to the monitor */
		UART_sendChar(c);

		if ((c == '\r') || (c == '\n'))
		{
			UART_sendString("\r\n");
			line[index] = '\0';

			if (index >= 2)
			{
				set_pid_value(line[0], atof(&line[1]));
				UART_printPID();
			}

			index = 0;
		}
		else if (index < (sizeof(line) - 1))
		{
			line[index++] = c;
		}
		else
		{
			index = 0;
			UART_sendString("\r\nInput too long. Use format P0.20, I0.01, or D0.05\r\n");
		}
	}
}

static void send_telemetry(uint16 desired_adc, uint16 feedback_adc, uint8 pwm_value)
{
	UART_sendString("Desired=");
	UART_sendInt(desired_adc);
	UART_sendString(" Feedback=");
	UART_sendInt(feedback_adc);
	UART_sendString(" Error=");
	UART_sendFloat2(error);
	UART_sendString(" PWM=");
	UART_sendInt(pwm_value);
	UART_sendString("\r\n");
}

uint8 PID_Compute(uint16 desired, uint16 actual)
{
	desired = (desired * 100) / 1023;
	actual = (actual * 100) / 1023;

	error = (float)desired - (float)actual;

	integral += error * (SAMPLE_TIME_MS / 1000.0);

	/* Anti-windup limit */
	if (integral > 500)
		integral = 500;
	else if (integral < -500)
		integral = -500;

	derivative = (error - previous_error) / (SAMPLE_TIME_MS / 1000.0);

	output = (Kp * error) + (Ki * integral) + (Kd * derivative);

	previous_error = error;

	if (output > 100)
		output = 100;
	else if (output < 0)
		output = 0;

	return (uint8)output;
}

int main(void)
{
	uint16 desired_adc = 0;
	uint16 feedback_adc = 0;
	uint8 pwm_value = 0;

	ADC_init();
	DcMotor_Init();
	UART_init();

	_delay_ms(5000);
	UART_sendString("Program is started\r\n");
	UART_sendString("Press H to stop telemetry and edit PID values. Press J to continue.\r\n");
	UART_printPID();

	while (1)
	{
		if (UART_available())
		{
			char command = UART_receive();
			if ((command == 'H') || (command == 'h'))
			{
				handle_pid_edit_mode();
			}
		}

		/* Potentiometer value */
		desired_adc = ADC_readChannel(POT_CHANNEL);

		/* Feedback motor voltage */
		feedback_adc = ADC_readChannel(FEEDBACK_CHANNEL);

		/* If potentiometer is very low, stop motor */
		if (desired_adc < 20)
		{
			pwm_value = 0;
			integral = 0;
			previous_error = 0;
			error = 0;
			DcMotor_Rotate(DC_MOTOR_STOP, 0);
		}
		else
		{
			pwm_value = PID_Compute(desired_adc, feedback_adc);
			DcMotor_Rotate(DC_MOTOR_CW, pwm_value);
		}

		send_telemetry(desired_adc, feedback_adc, pwm_value);

		_delay_ms(SAMPLE_TIME_MS);
	}
}
