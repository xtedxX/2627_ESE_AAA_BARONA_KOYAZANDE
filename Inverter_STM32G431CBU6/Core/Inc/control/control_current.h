/*
 * control_current.h
 *
 *  Created on: 2/12/2026
 *      Author: juanp
 */

#ifndef INC_CONTROL_CONTROL_CURRENT_H_
#define INC_CONTROL_CONTROL_CURRENT_H_


#include "control/control.h"      /* loop_t et enable_pwm_t */
#include "acquisition/analog.h"

typedef struct {
    h_motor_t *hmotor;
    h_analoginput_t *hanalog;

    float target;                 /* Consigne en A */

    float a1, a2;
    float b0, b1, b2;

    float e_k, e_k_1, e_k_2;
    float u_k, u_k_1, u_k_2;       /* Commande normalisee */

    float output_limit;           /* > 0 et <= 1 */

    loop_t loop_status;
    enable_pwm_t pwm_status;
    uint8_t reset;
} h_control_current_t;

extern h_control_current_t h_control_current1;

void controlCurrentInit(h_control_current_t *hctrl,
                        h_motor_t *hmotor,
                        h_analoginput_t *hanalog,
                        float a1, float a2,
                        float b0, float b1, float b2,
                        float output_limit);

void controlCurrentSetLoop(h_control_current_t *hctrl, loop_t mode);
void controlCurrentUpdate(h_control_current_t *hctrl);
void controlCurrentUpdateMotor(h_control_current_t *hctrl);
int controlCurrentSetCoeff(h_control_current_t *hctrl, char *coeff, float value);
int controlCurrentShellSetTarget(h_shell_t *shell, int argc, char **argv);
int controlCurrentShellSetCoeff(h_shell_t *shell, int argc, char **argv);

#endif

