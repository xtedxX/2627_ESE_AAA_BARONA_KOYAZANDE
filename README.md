![ENSEA](https://img.shields.io/badge/ENSEA-3A%20ESE-blue)
![MCU](https://img.shields.io/badge/STM32-STM32G431CBU6-03234B?logo=stmicroelectronics)
![HAL](https://img.shields.io/badge/Framework-STM32%20HAL%20%2F%20C-informational)
![Build](https://img.shields.io/badge/Build-CMake%20%2F%20STM32CubeIDE-green)


# 2627_ESE_AAA_BARONA_KOYAZANDE : Commande d'un Hacheur et Asservissement MCC

Compte rendu de TP Actionneurs et Automatique Appliquée (ENSEA, 3A ESE).  
Groupe : BARONA KOYAZANDE YOUSFI

## Structure du projet

```text
2627_ESE_AAA_BARONA_KOYAZANDE/
├── Inverter_STM32G431CBU6/
│   ├── Core/
│   │   ├── Inc/
│   │   │   ├── acquisition/        # Headers ADC (analog.h) et codeur (encoder.h)
│   │   │   ├── control/            # Headers moteur, vitesse et courant (motor.h, control.h, control_current.h)
│   │   │   ├── user_interface/     # Headers shell UART, boutons et NeoPixel
│   │   │   ├── app.h, state.h      # Point d'entrée applicatif et machine à états
│   │   │   └── main.h, adc.h, dma.h, gpio.h, tim.h, usart.h, usb.h
│   │   ├── Src/
│   │   │   ├── acquisition/
│   │   │   │   ├── analog.c        # Acquisition ADC2 + DMA (tensions/courants) et protection > 20 A
│   │   │   │   └── encoder.c       # Mesure de vitesse par codeur incrémental (TIM8)
│   │   │   ├── control/
│   │   │   │   ├── motor.c         # Pilotage PWM TIM1 et rampe d'accélération
│   │   │   │   ├── control.c       # Boucle externe de vitesse (100 Hz, correcteur PI Tustin)
│   │   │   │   └── control_current.c # Boucle interne de courant (40 kHz, correcteur PI Tustin)
│   │   │   ├── user_interface/
│   │   │   │   ├── shell.c         # Interface ligne de commande sur USART3 (115200 bauds)
│   │   │   │   ├── button.c        # Gestion des 3 boutons poussoirs
│   │   │   │   └── neopixel.c      # LED RGB (TIM3_CH1 + DMA), indication limitation de courant
│   │   │   ├── app.c               # init_device() et boucle périodique loop() (10 ms)
│   │   │   ├── state.c             # Machine à états (INIT, IDLE, LOOP_OPENED, LOOP_CLOSED)
│   │   │   └── main.c, adc.c, dma.c, gpio.c, tim.c, usart.c, usb.c
│   │   └── Startup/
│   ├── Drivers/                    # CMSIS et STM32G4xx HAL Driver
│   ├── Inverter_STM32G431CBU6.ioc  # Configuration STM32CubeMX
│   └── STM32G431CBUX_FLASH.ld      # Script de linkage STM32CubeIDE
├── docs/
│   ├── tek00000.png                # Oscillogramme Séance 1 (4 PWM complémentaires décalées, alpha = 0.6)
│   └── tek00001.png                # Oscillogramme Séance 3 (courant moteur, PWM et tension différentielle)
└── README.md
```



## 1. Objectifs et bilan de la Séance 1

Le TP porte sur le pilotage d'un moteur à courant continu (MCC) via un hacheur complet (pont en H) à partir d'un STM32G4 : génération de 4 PWM en commande complémentaire décalée avec temps mort, acquisition des capteurs (courant par ADC/DMA, vitesse par codeur incrémental) et asservissement en temps réel.

Travail réalisé lors de la Séance 1 :
- [x] Prise en main du projet `Inverter_STM32G431CBU6` et configuration des périphériques sous STM32CubeMX.
- [x] Génération des 4 signaux PWM complémentaires décalés sur `TIM1` (bras U et V) avec temps mort matériel.
- [x] Mise en place d'une console série (UART) pour modifier le rapport cyclique en direct.
- [x] Observation et validation des signaux PWM et du temps mort à l'oscilloscope pour $\alpha = 0{,}6$.
- [x] Validation par l'enseignant et premier essai de mise en rotation du moteur en boucle ouverte sur alimentation.

## 2. Configuration matérielle et brochage

Le projet cible un microcontrôleur `STM32G431CBU6` cadencé à `160 MHz` (`SYSCLK` issu du HSI `16 MHz` via la PLL : `PLLM = 1`, `PLLN = 20`, `PLLR = 2`).

| Périphérique | Signal / Fonction | Broche STM32 | Rôle |
| :--- | :--- | :--- | :--- |
| `TIM1_CH1` / `TIM1_CH1N` | `PWM_U_H` / `PWM_U_L` | `PA8` / `PB13` | Commande bras U (haut / bas) |
| `TIM1_CH2` / `TIM1_CH2N` | `PWM_V_H` / `PWM_V_L` | `PA9` / `PB14` | Commande bras V (haut / bas) |
| `TIM1_CH3` / `TIM1_CH3N` | `PWM_W_H` / `PWM_W_L` | `PA10` / `PB15` | Bras W (initialisé à `Pulse = 0`, non démarré) |
| `TIM8` | `ENC_A`, `ENC_B`, `ENC_Z` | `PA15`, `PB8`, `PB6` | Interface codeur incrémental (préparée pour la suite) |
| `USART2` / `USART3` | Console série | `115200 bauds, 8N1` | Communication terminal PC |

## 3. Génération des 4 PWM complémentaires décalées

Dans `Core/Src/tim.c`, `TIM1` est configuré en mode centré (`TIM_COUNTERMODE_CENTERALIGNED1`) sans prédiviseur (`Prescaler = 0`, horloge timer à `160 MHz`), avec une période `ARR = 399` (`PWM_MAX = 399`, soit 400 pas). Le temps mort matériel vaut `50` ticks : avec `CLKDIV = 1` ($T_{dts} = 6{,}25\text{ ns}$), cela donne $312{,}5\text{ ns}$. Les sorties principales et complémentaires sont activées via `HAL_TIM_PWM_Start` et `HAL_TIMEx_PWMN_Start` sur `TIM_CHANNEL_1` et `TIM_CHANNEL_2`.

Dans `Core/Src/main.c`, `Motor_SetDutyCycle(50)` est appelé avant le démarrage des sorties PWM pour placer le pont au neutre (tension moyenne nulle aux bornes du moteur à $\alpha = 50\,\%$). La fonction `Motor_SetDutyCycle(uint8_t duty_percent)` applique ensuite des rapports cycliques inverses sur les deux bras :
- Bras U (`TIM_CHANNEL_1`) : `CCR1 = ccr`
- Bras V (`TIM_CHANNEL_2`) : `CCR2 = PWM_MAX - ccr`

À $\alpha = 50\,\%$, les deux bras ont le même rapport cyclique et la tension moyenne différentielle $U_{mot}$ est nulle. Pour $\alpha > 50\,\%$ (par exemple $60\,\%$), le moteur tourne dans un sens ; pour $\alpha < 50\,\%$, il tourne dans le sens opposé.

## 4. Interface Console UART

Une console par interruption (`HAL_UART_Receive_IT`) permet de modifier `target_duty` depuis un terminal série à `115200 bauds` :

| Commande | Effet |
| :--- | :--- |
| `duty <0..100>` | Fixe le rapport cyclique cible entre `0 %` et `100 %` (ex. `duty 75`) |
| `<0..100>` | Raccourci numérique équivalent à `duty <0..100>` |
| `stop` | Ramène la consigne au neutre (`50 %`) |

La boucle principale (`while (1)`) lit le drapeau `uart_cmd_ready` de façon non bloquante et met à jour la PWM toutes les `10 ms`.

## 5. Validation expérimentale (Séance 1)

Les 4 signaux de commande (`TIM1_CH1`, `TIM1_CH1N`, `TIM1_CH2`, `TIM1_CH2N`) ont été relevés à l'oscilloscope pour une consigne $\alpha = 0{,}6$ ($60\,\%$) :

![Oscillogramme des 4 PWM complémentaires décalées pour alpha = 0.6](docs/tek00000.png)

La capture montre la symétrie du mode Center-Aligned et l'opposition de phase entre les deux bras du pont. La voie `D5` (bras U) mesure un rapport cyclique de `58.85 %` (pour $\alpha = 60\,\%$ moins le temps mort), et la voie `D3` (bras V) mesure `38.74 %` (pour $1 - \alpha = 40\,\%$ moins le temps mort). Le temps mort entre chaque commutation haute/basse (`D5`/`D4` et `D3`/`D2`) est visible, ce qui empêche tout court-circuit de bras (*shoot-through*).

Le moteur a d'abord été directement relié au 18V et il tournait bien. Puis
après vérification de ces signaux par l'encadrant, le moteur a été branché cette fois sur la carte et mis en rotation à l'aide des PWM générées.

## 6. Séance 2 : Architecture modulaire, rampe et capteurs

Lors de la deuxième séance, le code de `main.c` a été réorganisé autour de `Core/Src/app.c` (`init_device()` et `loop()`) et d'une machine à états (`Core/Src/state.c`). Les modules sont répartis en trois dossiers :
- `Core/Src/user_interface/` : `shell.c` (sur `USART3` à `115200 bauds`), `button.c` (3 boutons) et `neopixel.c` (LED pilotée par `TIM3_CH1` en DMA).
- `Core/Src/acquisition/` : `analog.c` (tensions et courants via `ADC2` + DMA) et `encoder.c` (vitesse via `TIM8`).
- `Core/Src/control/` : `motor.c` (pilotage PWM avec rampe) et `control.c` (correcteur discret IIR).

### Cadencement et mise à jour PWM

Le timer `TIM4` (`Prescaler = 159`, `Period = 9999`) génère une interruption toutes les `10 ms` (`100 Hz`) qui cadence la boucle `loop()`. Sur `TIM1`, la configuration passe en comptage simple (`Prescaler = 3`, `Period = 999`), soit une fréquence PWM de `40 kHz` à `160 MHz` avec un temps mort maintenu à `50` ticks (`312,5 ns`).

Dans `Core/Src/control/motor.c`, `motorUpdate()` fait évoluer le rapport cyclique vers `ccr_target` par pas de `MOTOR_RAMP_STEP = 2` toutes les `10 ms`, avec une saturation matérielle entre `10` et `ARR - 10`. Plusieurs commandes ont été ajoutées au shell : `start`, `stop`, `SET_CCR`, `speed`, `setMotorDuty` et `setMotorRPM`.

### Acquisition des courants et tensions (`ADC2` + DMA)

Le convertisseur `ADC2` (12 bits, 6 voies en mode Scan avec DMA continu) est déclenché par `TIM1_TRGO` pour synchroniser la mesure avec les PWM. La conversion physique dans `analog.c` suit :

$$\text{valeur} = \left(\frac{\text{raw} \times 3{,}3}{4096} - \text{offset}\right) \times \text{gain}$$

- Voies `0..2` (tensions de phase U, V, W) : `gain = 10,9`, `offset = 0 V`.
- Voies `3..5` (courants de phase U, V, W, capteur `50 mV/A`) : `gain = 20`, `offset = 2,483 V`.

La commande `getCurrent` affiche les trois courants `I_u`, `I_v` et `I_w`. Dans `HAL_ADC_ConvCpltCallback()`, une protection coupe les PWM (`motorStop()`) si `|I_u| > 20 A`.

### Mesure de vitesse par codeur (`TIM8`) et asservissement

Le timer `TIM8` est configuré en mode encodeur (`TIM_ENCODERMODE_TI1`) sur `PA15` (`ENC_A`), `PB8` (`ENC_B`) et `PB6` (`ENC_Z`). Toutes les `10 ms`, `encoderUpdate()` lit l'écart de pas autour du point milieu `32768`, réinitialise le compteur et calcule la vitesse en tr/min avec le gain `-2.9296875` (`-1 * (60 * 100) / (1024 * 2)` pour un codeur 1024 points par tour en comptage $\times 2$). La commande `getSpeed` affiche cette vitesse dans le terminal.

Enfin, `control.c` et `state.c` mettent en place la machine à états (`STATE_IDLE`, `STATE_LOOP_OPENED`, `STATE_LOOP_CLOSED`) et l'équation aux différences d'ordre 2 (`a1`, `a2`, `b0`, `b1`, `b2`), pilotables depuis le shell (`setControlMode`, `setControlCoeff`, `setControlTarget`, `setKp`) pour l'asservissement en vitesse.

## 7. Séance 3 : Asservissement en cascade (courant et vitesse)

Lors de la troisième séance, l'asservissement complet en cascade a été implanté : une boucle interne de courant rapide à `40 kHz` est pilotée par une boucle externe de vitesse à `100 Hz`. Les paramètres moteur dans `Core/Src/app.c` ont été mis à jour à `Vmax = 48 V` et `speed_max = 3000 tr/min`.

### Boucle interne de courant (`40 kHz`)

Le module `Core/Src/control/control_current.c` exécute la régulation de courant directement dans `HAL_ADC_ConvCpltCallback()`, à la fréquence d'échantillonnage de `ADC2` (`40 kHz`, déclenché par `TIM1_TRGO`). Avant la mise en route, `analogInputInit()` lance `HAL_ADCEx_Calibration_Start()`, initialise l'offset zéro-courant à `2.435 V` et ajoute la commande shell `calibrateCurrent` pour recalibrer les capteurs à l'arrêt.

Le correcteur de courant utilise une équation aux différences (discrétisation de Tustin pour $P = 0{,}009$ et $I = 18$) :
- Coefficients : `a1 = -1.0f`, `a2 = 0.0f`, `b0 = 0.009225f`, `b1 = -0.008775f`, `b2 = 0.0f`.
- Sortie : rapport cyclique $\alpha$ saturé dans `[0, 1]` (autour de `0.5f` pour $0\text{ V}$ différentiel), avec anti-windup par mémorisation de la commande saturée et application directe sur `TIM1` via `controlCurrentUpdateMotor()`.
- Commandes shell ajoutées : `setCurrentTarget` et `setCurrentCoeff`.

### Boucle externe de vitesse (`100 Hz`) et limitation de courant

Toutes les `10 ms` dans `loop()`, `controlUpdate()` calcule l'erreur de vitesse en tr/min à partir de `encoderGetSpeed()`. Le correcteur PI discret (discrétisation de Tustin pour $P = 0{,}224$ et $I = 0{,}061$ en $\text{rad/s}$, converti pour les tr/min) utilise `a1 = -1.0f`, `a2 = 0.0f`, `b0 = 0.023489f`, `b1 = -0.023425f`, `b2 = 0.0f`.

Sa sortie fournit la consigne de courant (en ampères) à la boucle interne, avec une saturation par défaut à `±5.0 A` (`output_limit`, modifiable via `setSpeedCurrentLimit`) et anti-windup. Lorsque cette limitation de courant est atteinte (`current_limited` ou `|I_u| >= output_limit`), `app.c` allume la LED NeoPixel en bleu (`neoPixelSetRGBColor(&h_ledstring1, 0, 0, 0, 100)`). La coupure de sécurité si `|I_u| > 20 A` reste active dans l'interruption ADC.

### Validation expérimentale (Séance 3)

L'oscillogramme ci-dessous montre le comportement du moteur alimenté en PWM complémentaire décalée :

![Oscillogramme courant moteur, PWM et tension différentielle](docs/tek00001.png)

On observe sur la voie `1` (`29.4 A/div`) l'ondulation triangulaire du courant moteur (`PA4=IA`) à la fréquence apparente doublée par la commande décalée. Les voies logiques `D5`/`D4` et `D3`/`D2` affichent les quatre signaux PWM (`D2` : `Rapp. cycl+ = 65.08 %`), et la voie `2` (`50.0 V/div`) montre la tension différentielle aux bornes du moteur commutant entre `0 V` et la tension de bus avec une valeur moyenne mesurée de `-16.54 V`.
