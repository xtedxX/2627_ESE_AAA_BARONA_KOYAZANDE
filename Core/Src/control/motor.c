#include <stdio.h>
#include <stdlib.h>
#include "control/motor.h"
#include "main.h"
#include "tim.h"

#define MOTOR_RAMP_STEP 2U

h_motor_t h_motor1;

/* Init */
HAL_StatusTypeDef motorInit(h_motor_t *motor,
		TIM_HandleTypeDef* htim,
		uint32_t channels,
		float k, float vmax, float speed_max){

	motor->htim = htim;
	motor->channels = channels;
	motor->k = k;
	motor->vmax = vmax;
	motor->speed_max = speed_max;

	motor->speed_target = 0;
	motor->duty = 0.5+motor->speed_target/(2*motor->speed_max);

	motor->ccr = __HAL_TIM_GET_AUTORELOAD(motor->htim)/2;
	motor->ccr_target = __HAL_TIM_GET_AUTORELOAD(motor->htim)/2;

	motor->started = 0;

	shellAdd(&hshell1, "start", motorShellStart, "Start PWM (50% duty, speed 0)");
	shellAdd(&hshell1, "stop", motorShellStop, "Stop PWM generation");
	shellAdd(&hshell1, "SET_CCR", motorShellSetCCR, "Directly set CCR value (10..ARR-10)");
	shellAdd(&hshell1, "speed", motorShellSpeed, "Set speed/CCR with progressive ramp");
	shellAdd(&hshell1, "setMotorDuty", motorShellSetDuty, "Set instant duty cycle (0..1)");
	shellAdd(&hshell1, "setMotorRPM", motorShellSetRPM, "Set instant RPM Target");

	// Start PWM on boot at 50% duty (0V differential neutral), matching previous test code
	motorStart(motor);

	return HAL_OK;
}


/* RPM -> duty */
HAL_StatusTypeDef motorSetSpeed(h_motor_t *motor, float rpm){

	if(rpm > motor->speed_max) rpm = motor->speed_max;
	if(rpm < -motor->speed_max) rpm = -motor->speed_max;

	motor->speed_target = rpm;

	motor->duty = 0.5 + (0.5 * rpm / motor->speed_max);

	motorUpdate(motor);

	return HAL_OK;
}


HAL_StatusTypeDef motorSetDutyCycle(h_motor_t *motor, float duty){
	if(duty > 1.0f) duty = 1.0f;
	if(duty < 0.0f) duty = 0.0f;

	motor->duty = duty;
	motor->ccr_target = (uint32_t)(duty * __HAL_TIM_GET_AUTORELOAD(motor->htim));

	motorUpdate(motor);

	return HAL_OK;
}

/* Application PWM */
HAL_StatusTypeDef motorUpdate(h_motor_t *motor){

	uint32_t ARR = __HAL_TIM_GET_AUTORELOAD(motor->htim);

	if(motor->ccr_target > ARR-10) motor->ccr_target = ARR-10;
	if(motor->ccr_target < 10) motor->ccr_target = 10;

	if(motor->ccr < motor->ccr_target){
		if(motor->ccr_target - motor->ccr <= MOTOR_RAMP_STEP){
			motor->ccr = motor->ccr_target;
		} else {
			motor->ccr += MOTOR_RAMP_STEP;
		}
	}
	else if (motor->ccr > motor->ccr_target){
		if(motor->ccr - motor->ccr_target <= MOTOR_RAMP_STEP){
			motor->ccr = motor->ccr_target;
		} else {
			motor->ccr -= MOTOR_RAMP_STEP;
		}
	}

	__HAL_TIM_SET_COMPARE(motor->htim, TIM_CHANNEL_1, motor->ccr);
	__HAL_TIM_SET_COMPARE(motor->htim, TIM_CHANNEL_2, ARR-motor->ccr);

	return HAL_OK;
}

/* Start */
HAL_StatusTypeDef motorStart(h_motor_t *motor){

	motorUpdate(motor);

	motor->speed_target = 0;
	motor->duty = 0.5;

	HAL_TIM_PWM_Start(motor->htim, TIM_CHANNEL_1);
	HAL_TIMEx_PWMN_Start(motor->htim, TIM_CHANNEL_1);

	HAL_TIM_PWM_Start(motor->htim, TIM_CHANNEL_2);
	HAL_TIMEx_PWMN_Start(motor->htim, TIM_CHANNEL_2);

	motor->started = 1;

	return HAL_OK;
}

/* Stop */
HAL_StatusTypeDef motorStop(h_motor_t *motor){

	HAL_TIM_PWM_Stop(motor->htim, TIM_CHANNEL_1);
	HAL_TIMEx_PWMN_Stop(motor->htim, TIM_CHANNEL_1);

	HAL_TIM_PWM_Stop(motor->htim, TIM_CHANNEL_2);
	HAL_TIMEx_PWMN_Stop(motor->htim, TIM_CHANNEL_2);

	motor->speed_target = 0;
	motor->duty = 0.5;

	motor->started = 0;

	return HAL_OK;
}

/* Debug */
HAL_StatusTypeDef motorPrint(h_motor_t *motor){

	printf("Speed: %.2f rpm\tDuty: %.2f\r\n",
			motor->speed_target,
			motor->duty);

	return HAL_OK;
}

int motorShellSetDuty(h_shell_t* h_shell, int argc, char** argv){
	if(argc != 2) return 1;
	float duty = atof(argv[1]);
	if(duty < 0 || 1 < duty) return 1;

	motorSetSpeed(&h_motor1, (2*duty-1)*h_motor1.speed_max);

	return 0;
}

int motorShellSetRPM(h_shell_t* h_shell, int argc, char** argv){
	if(argc != 2) return 1;
	float rpm = atof(argv[1]);
	if(rpm < -h_motor1.speed_max || rpm > h_motor1.speed_max) return 1;

	motorSetSpeed(&h_motor1, rpm);

	return 0;
}

int motorShellStart(h_shell_t* h_shell, int argc, char** argv){
	if(argc != 1) return 1;
	motorStart(&h_motor1);
	return 0;
}

int motorShellStop(h_shell_t* h_shell, int argc, char** argv){
	if(argc != 1) return 1;
	motorStop(&h_motor1);
	return 0;
}

int motorShellSetCCR(h_shell_t* h_shell, int argc, char** argv){
	if(argc != 2) return 1;
	int val = atoi(argv[1]);
	uint32_t ARR = __HAL_TIM_GET_AUTORELOAD(h_motor1.htim);

	if(val > (int)(ARR - 10)){
		val = (int)(ARR - 10);
	} else if(val < 10){
		val = 10;
	}

	h_motor1.ccr = (uint32_t)val;
	h_motor1.ccr_target = (uint32_t)val;
	h_motor1.duty = (float)val / (float)ARR;

	__HAL_TIM_SET_COMPARE(h_motor1.htim, TIM_CHANNEL_1, h_motor1.ccr);
	__HAL_TIM_SET_COMPARE(h_motor1.htim, TIM_CHANNEL_2, ARR - h_motor1.ccr);

	printf("SET_CCR: applied %d (ARR=%lu)\r\n", val, (unsigned long)ARR);
	return 0;
}

int motorShellSpeed(h_shell_t* h_shell, int argc, char** argv){
	if(argc != 2) return 1;
	int val = atoi(argv[1]);
	uint32_t ARR = __HAL_TIM_GET_AUTORELOAD(h_motor1.htim);

	if(val > (int)(ARR - 10)){
		val = (int)(ARR - 10);
	} else if(val < 10){
		val = 10;
	}

	h_motor1.ccr_target = (uint32_t)val;
	h_motor1.duty = (float)val / (float)ARR;

	printf("Target CCR set to %d (ramping gently to limit current)\r\n", val);
	return 0;
}
