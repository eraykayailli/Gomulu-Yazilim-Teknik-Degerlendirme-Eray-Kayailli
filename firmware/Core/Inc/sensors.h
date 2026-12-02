/**
 * @file    sensors.h
 * @brief   ADC uzerinden duman ve sicaklik sensoru okuma
 */
#ifndef SENSORS_H
#define SENSORS_H

#include "fire_alarm.h"

/** Iki sensoru da okur.  */
void Sensors_Read(SensorSample_t *out);

#endif
