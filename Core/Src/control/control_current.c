/*
 * control_current.c
 *
 *  Created on: 2/12/2026
 *      Author: juanp
 */

#include "control/control_current.h"
#include <stdlib.h>
#include <string.h>

h_control_current_t h_control_current1;


int controlCurrentShellSetTarget(h_shell_t *shell, int argc, char **argv)
{
	(void)shell;
	if(argc != 2) return 1;

	h_control_current1.target = atof(argv[1]);
	return 0;
}

int controlCurrentSetCoeff(h_control_current_t *hctrl, char *coeff, float value)
{
	if(strcmp(coeff, "a1") == 0){
		hctrl->a1 = value;
		return 0;
	}
	else if(strcmp(coeff, "a2") == 0){
		hctrl->a2 = value;
		return 0;
	}
	else if(strcmp(coeff, "b0") == 0){
		hctrl->b0 = value;
		return 0;
	}
	else if(strcmp(coeff, "b1") == 0){
		hctrl->b1 = value;
		return 0;
	}
	else if(strcmp(coeff, "b2") == 0){
		hctrl->b2 = value;
		return 0;
	}

	return 1;
}

int controlCurrentShellSetCoeff(h_shell_t *shell, int argc, char **argv)
{
	(void)shell;
	if(argc != 3) return 1;

	return controlCurrentSetCoeff(&h_control_current1, argv[1], atof(argv[2]));
}


/* Initialisation du controleur de courant */
void controlCurrentInit(h_control_current_t *hctrl,
		h_motor_t *hmotor,
		h_analoginput_t *hanalog,
		float a1, float a2,
		float b0, float b1, float b2,
		float output_limit)
{
	hctrl->hmotor = hmotor;
	hctrl->hanalog = hanalog;
	hctrl->target = 0.0f;

	hctrl->a1 = a1;
	hctrl->a2 = a2;
	hctrl->b0 = b0;
	hctrl->b1 = b1;
	hctrl->b2 = b2;

	hctrl->output_limit = output_limit;

	hctrl->e_k = 0.0f;
	hctrl->e_k_1 = 0.0f;
	hctrl->e_k_2 = 0.0f;

	/* alpha in [0, 1] -> 0.5f corresponds to 0 V differential */
	hctrl->u_k = 0.5f;
	hctrl->u_k_1 = 0.5f;
	hctrl->u_k_2 = 0.5f;

	hctrl->loop_status = LOOP_UNDEFINED;
	hctrl->pwm_status = PWM_DISABLED;
	hctrl->reset = 1;

	shellAdd(&hshell1, "setCurrentCoeff", controlCurrentShellSetCoeff, "set current a1, a2, b0, b1, b2 coeff");
}

/* Changement de mode : PWM desactivee avant reconfiguration */
void controlCurrentSetLoop(h_control_current_t *hctrl, loop_t mode)
{
	hctrl->pwm_status = PWM_DISABLED;
	hctrl->loop_status = mode;
	hctrl->target = 0.0f;
	hctrl->reset = 1;

	motorStop(hctrl->hmotor);
}

/*
 * Appeler a periode fixe, apres actualisation du courant signe.
 * values[3] contient deja le courant corrige en amperes.
 */
void controlCurrentUpdate(h_control_current_t *hctrl)
{
	if(hctrl->reset ||
			hctrl->pwm_status == PWM_DISABLED ||
			hctrl->loop_status == LOOP_UNDEFINED){

		hctrl->e_k = 0.0f;
		hctrl->e_k_1 = 0.0f;
		hctrl->e_k_2 = 0.0f;

		/* alpha in [0, 1] -> start at 0.5 (0 V differential) */
		hctrl->u_k = 0.5f;
		hctrl->u_k_1 = 0.5f;
		hctrl->u_k_2 = 0.5f;

		hctrl->reset = 0;
	}

	if(hctrl->pwm_status == PWM_DISABLED ||
			hctrl->loop_status == LOOP_UNDEFINED){
		return;
	}

	hctrl->e_k = hctrl->target - hctrl->hanalog->values[3];

	if(hctrl->loop_status == LOOP_CLOSED){
		/* Correcteur discret, comme dans control.c -> sortie alpha dans [0, 1] */
		hctrl->u_k = hctrl->b0 * hctrl->e_k
				+ hctrl->b1 * hctrl->e_k_1
				+ hctrl->b2 * hctrl->e_k_2
				- hctrl->a1 * hctrl->u_k_1
				- hctrl->a2 * hctrl->u_k_2;
	}
	else {
		/* En boucle ouverte, target represente directement alpha dans [0, 1]. */
		hctrl->u_k = hctrl->target;
	}

	/* Saturation [0, output_limit] (alpha in [0, 1]) avec anti-windup par memorisation saturee */
	if(hctrl->u_k > hctrl->output_limit){
		hctrl->u_k = hctrl->output_limit;
	}

	if(hctrl->u_k < 0.0f){
		hctrl->u_k = 0.0f;
	}

	hctrl->e_k_2 = hctrl->e_k_1;
	hctrl->e_k_1 = hctrl->e_k;

	/* Memoriser la commande saturee. */
	hctrl->u_k_2 = hctrl->u_k_1;
	hctrl->u_k_1 = hctrl->u_k;
}

/* Application directe du PWM (alpha in [0, 1]), sans rampe et sans speed_max */
void controlCurrentUpdateMotor(h_control_current_t *hctrl)
{
	h_motor_t *motor = hctrl->hmotor;

	if(hctrl->pwm_status == PWM_DISABLED ||
			hctrl->loop_status == LOOP_UNDEFINED){
		return;
	}

	uint32_t arr = __HAL_TIM_GET_AUTORELOAD(motor->htim);
	if(arr <= 20U) return;

	float duty = hctrl->u_k;
	uint32_t ccr = (uint32_t)(duty * arr);

	/* Memes marges que motorUpdate(). */
	if(ccr < 10U) ccr = 10U;
	if(ccr > arr - 10U) ccr = arr - 10U;

	motor->ccr = ccr;
	motor->ccr_target = ccr;
	motor->duty = (float)ccr / (float)arr;

	__HAL_TIM_SET_COMPARE(motor->htim, TIM_CHANNEL_1, ccr);
	__HAL_TIM_SET_COMPARE(motor->htim, TIM_CHANNEL_2, arr - ccr);

	if(!motor->started){
		motorStart(motor);
	}
}
