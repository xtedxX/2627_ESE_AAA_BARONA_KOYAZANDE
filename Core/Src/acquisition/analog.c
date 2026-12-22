#include <stdio.h>
#include <stdlib.h>
#include "acquisition/analog.h"
#include "user_interface/shell.h"
#include "control/motor.h"
#include "control/control.h"
#include "control/control_current.h"
#include "adc.h"
#include "main.h"
#include "tim.h"

#define DIV_FREQ 400
h_analoginput_t h_analogInput1;
uint32_t idx_div = 0;
float I_u = 0;

HAL_StatusTypeDef analogInputInit(h_analoginput_t *analogInput, ADC_HandleTypeDef* hadc, int nb_channels){
	analogInput->hadc = hadc;
	analogInput->nb_channels = nb_channels;

	analogInput->offset[3] = 2.435f; // I_u zero-current voltage
	analogInput->offset[4] = 2.435f; // I_v zero-current voltage
	analogInput->offset[5] = 2.435f; // I_w zero-current voltage

	HAL_ADCEx_Calibration_Start(analogInput->hadc, ADC_SINGLE_ENDED);
    HAL_ADC_Start_DMA(analogInput->hadc, (uint32_t*) analogInput->raw_values, (uint32_t) analogInput->nb_channels);
	shellAdd(&hshell1, "getCurrent", analogShellGetCurrent, "Get measured motor currents");
	shellAdd(&hshell1, "calibrateCurrent", analogShellCalibrateCurrent, "Zero current sensor offsets (stop PWM first)");
    return HAL_OK;
}

HAL_StatusTypeDef analogInputPrint(h_analoginput_t *analogInput)
{
	for(int idx = 0; idx < analogInput->nb_channels; idx++){
		analogInput->values[idx] = (((float)analogInput->raw_values[idx]*3.3/4096.0)-analogInput->offset[idx])*analogInput->gain[idx];
//		printf("%4d, %2.3f %c \t", analogInput->raw_values[idx], analogInput->values[idx], analogInput->unit[idx]);

	}
//	printf("U_u:%.3f,",analogInput->values[0]);
//	printf("U_v:%.3f,",analogInput->values[1]);
//	printf("I_u:%.3f,",analogInput->values[3]);
//	printf("I_v:%.3f",analogInput->values[4]);
//	printf("\r\n");
    return HAL_OK;
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc){
	if(hadc->Instance != ADC2){
		return;
	}

	/* Convert phase currents at 40 kHz for the inner current loop */
	for(int idx = 3; idx < h_analogInput1.nb_channels; idx++){
		float v = ((float)h_analogInput1.raw_values[idx] * 3.3f) / 4096.0f;
		h_analogInput1.values[idx] = (v - h_analogInput1.offset[idx]) * h_analogInput1.gain[idx];
	}

	I_u = h_analogInput1.values[3];
	if(I_u < 0) I_u = -I_u;
	if(I_u > 20.0f){
		h_control1.pwm_status = PWM_DISABLED;
		h_control_current1.pwm_status = PWM_DISABLED;
		motorStop(&h_motor1);
		return;
	}

	controlCurrentUpdate(&h_control_current1);
	controlCurrentUpdateMotor(&h_control_current1);

	idx_div = (idx_div + 1) % DIV_FREQ;
	if(idx_div == 0) {
		analogInputPrint(&h_analogInput1);
	}
}

int analogShellGetCurrent(h_shell_t* h_shell, int argc, char** argv)
{
	(void)h_shell;
	(void)argv;
	if (argc != 1) return 1;

	float v[ADC_MAX_CHANNELS];

	for (int idx = 0; idx < h_analogInput1.nb_channels; idx++)
	{
		v[idx] = ((float)h_analogInput1.raw_values[idx] * 3.3f) / 4096.0f;
		h_analogInput1.values[idx] = (v[idx] - h_analogInput1.offset[idx]) * h_analogInput1.gain[idx];
	}

	printf("RAW [u,v,w]: %4u, %4u, %4u\r\n",
	       (unsigned int)h_analogInput1.raw_values[3],
	       (unsigned int)h_analogInput1.raw_values[4],
	       (unsigned int)h_analogInput1.raw_values[5]);

	printf("VOLT[u,v,w]: %5.3f V, %5.3f V, %5.3f V\r\n",
	       v[3], v[4], v[5]);

	printf("OFF [u,v,w]: %5.3f V, %5.3f V, %5.3f V | GAIN: %.2f, %.2f, %.2f\r\n",
	       h_analogInput1.offset[3], h_analogInput1.offset[4], h_analogInput1.offset[5],
	       h_analogInput1.gain[3],   h_analogInput1.gain[4],   h_analogInput1.gain[5]);

	printf("CURR[u,v,w]: %6.2f A, %6.2f A, %6.2f A\r\n",
	       h_analogInput1.values[3],
	       h_analogInput1.values[4],
	       h_analogInput1.values[5]);

	return 0;
}

int analogShellCalibrateCurrent(h_shell_t* h_shell, int argc, char** argv)
{
	(void)h_shell;
	(void)argv;
	if (argc != 1) return 1;

	if (h_motor1.started) {
		printf("Error: stop PWM first ('stop') before calibrating zero-current offsets.\r\n");
		return 1;
	}

	const uint32_t samples = 256U;
	uint32_t sum[3] = {0U, 0U, 0U};

	for (uint32_t s = 0; s < samples; s++) {
		sum[0] += h_analogInput1.raw_values[3];
		sum[1] += h_analogInput1.raw_values[4];
		sum[2] += h_analogInput1.raw_values[5];
		for (volatile uint32_t d = 0; d < 1000U; d++) {
			__NOP();
		}
	}

	for (int ch = 0; ch < 3; ch++) {
		float avg_raw = (float)sum[ch] / (float)samples;
		h_analogInput1.offset[3 + ch] = (avg_raw * 3.3f) / 4096.0f;
		h_analogInput1.values[3 + ch] = 0.0f;
	}

	printf("Calibrated OFF [u,v,w]: %.3f V, %.3f V, %.3f V\r\n",
	       h_analogInput1.offset[3],
	       h_analogInput1.offset[4],
	       h_analogInput1.offset[5]);

	return 0;
}
