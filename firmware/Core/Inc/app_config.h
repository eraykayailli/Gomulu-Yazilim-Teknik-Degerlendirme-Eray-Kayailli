
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#ifndef SENSOR_SIMULATION
#define SENSOR_SIMULATION           1
#endif

#ifndef SIM_AUTO_BUTTON
#define SIM_AUTO_BUTTON             1
#endif


#define ADC_VREF_MV                 3300u
#define ADC_MAX_RAW                 4095u
#define ADC_OVERSAMPLE_COUNT        8u
#define ADC_POLL_TIMEOUT_MS         10u


#define SAMPLE_PERIOD_MS            1000u
#define BUTTON_DEBOUNCE_MS          200u


#define TEMP_OFFSET_MV              500
#define TEMP_VALID_MIN_MV           100u
#define TEMP_VALID_MAX_MV           2000u


/* Duman sensoru           */

#define SMOKE_ZERO_MV               300u
#define SMOKE_FULL_MV               3000u
#define SMOKE_VALID_MIN_MV          150u
#define SMOKE_VALID_MAX_MV          3150u


/* Alarm esikleri          */

#define TEMP_ALARM_THRESHOLD_DC     570     /* 57.0 °C  */
#define TEMP_CLEAR_THRESHOLD_DC     540     /* 54.0 °C - reset icin histerezis    */
#define SMOKE_ALARM_THRESHOLD_PCT   30u     /* %30                                */
#define SMOKE_CLEAR_THRESHOLD_PCT   25u     /* %25 - reset icin histerezis        */


/* Filtreler                                                                  */

#define ALARM_CONFIRM_COUNT         3u      /* ALARM        */
#define FAULT_CONFIRM_COUNT         3u      /*  FAULT     */
#define FAULT_RECOVER_COUNT         3u      /*  fault biter */

#endif
