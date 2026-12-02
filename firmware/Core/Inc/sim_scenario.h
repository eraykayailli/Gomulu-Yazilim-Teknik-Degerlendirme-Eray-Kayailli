/**
 * @file    sim_scenario.h
 * @brief
 */
#ifndef SIM_SCENARIO_H
#define SIM_SCENARIO_H

#include <stdint.h>
#include <stdbool.h>
#include "fire_alarm.h"

typedef struct {
    uint16_t      temp_mv;        /* Simule sicaklik sensoru cikisi (mV)       */
    uint16_t      smoke_mv;       /* Simule duman sensoru cikisi (mV)          */
    bool          reset_press;    /* Bu olcumden sonra reset butonuna basilir  */
    SystemState_t expected;       /* Bu adimdan sonra beklenen durum (test)    */
    const char   *note;           /* Aciklama                 */
} SimStep_t;


const SimStep_t *SimScenario_Next(void);
uint32_t         SimScenario_Length(void);
const SimStep_t *SimScenario_Get(uint32_t index);
uint16_t         SimScenario_MilliVoltToRaw(uint16_t mv);

#endif
