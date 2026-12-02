
#ifndef FIRE_ALARM_H
#define FIRE_ALARM_H

#include <stdint.h>
#include <stdbool.h>

/** Sistem durumlari */
typedef enum {
    SYS_STATE_NORMAL = 0,
    SYS_STATE_ALARM,
    SYS_STATE_FAULT
} SystemState_t;

/** Reset butonu isteginin sonucu */
typedef enum {
    RESET_ACCEPTED = 0,         /* Alarm temiz         */
    RESET_REJECTED_ACTIVE,      /* Alarm kosulu suruyor, alarmda kalindi    */
    RESET_NOT_IN_ALARM          /* Zaten alarmda degil          */
} ResetResult_t;


typedef struct {
    uint16_t temp_raw;          /* 0..4095                                  */
    uint16_t smoke_raw;         /* 0..4095                                  */
    bool     temp_read_ok;      /* ADC okumasi basarili mi (timeout vb.)    */
    bool     smoke_read_ok;
} SensorSample_t;

/** Tek bir sensorun izleme bilgisi */
typedef struct {
    bool     valid;             /* Son olcum gecerli araliktaydi           */
    bool     fault;             /* Onaylanmis sensor hatasi                */
    bool     over_threshold;    /* Son olcum alarm esiginin ustunde        */
    uint8_t  over_count;        /* Art arda esik asimi sayaci              */
    uint8_t  invalid_count;     /* Art arda gecersiz olcum sayaci          */
    uint8_t  valid_count;       /* Fault'tan cikis icin art arda gecerli   */
} SensorMonitor_t;

/** Alarm sisteminin tum durumu */
typedef struct {
    SystemState_t   state;
    SensorMonitor_t temp;
    SensorMonitor_t smoke;
    int16_t         temp_dC;    /* Son sicaklik, 0.1 °C biriminde          */
    uint8_t         smoke_pct;  /* Son duman seviyesi                   */
    uint16_t        temp_raw;
    uint16_t        smoke_raw;
} FireAlarm_t;

void           FireAlarm_Init(FireAlarm_t *fa);
void           FireAlarm_Process(FireAlarm_t *fa, const SensorSample_t *sample);
ResetResult_t  FireAlarm_RequestReset(FireAlarm_t *fa);
bool           FireAlarm_IsConditionActive(const FireAlarm_t *fa);
const char    *FireAlarm_StateName(SystemState_t s);

/* Donusum yardimcilari  */
uint32_t FireAlarm_RawToMilliVolt(uint16_t raw);
int16_t  FireAlarm_MilliVoltToTempDC(uint32_t mv);
uint8_t  FireAlarm_MilliVoltToSmokePct(uint32_t mv);

#endif
