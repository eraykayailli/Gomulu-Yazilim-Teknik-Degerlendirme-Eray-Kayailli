/**
 * @file    fire_alarm.c
 * @brief   Yangin alarm karar mantigi (donanimdan bagimsiz).
 *

 */
#include "fire_alarm.h"
#include "app_config.h"

#include <string.h>

/* ------------------------------------------------------------------------- */
/* Donusumler                                                                */
/* ------------------------------------------------------------------------- */
uint32_t FireAlarm_RawToMilliVolt(uint16_t raw)
{
    if (raw > ADC_MAX_RAW) {
        raw = ADC_MAX_RAW;
    }

    return ((uint32_t)raw * ADC_VREF_MV + (ADC_MAX_RAW / 2u)) / ADC_MAX_RAW;
}

int16_t FireAlarm_MilliVoltToTempDC(uint32_t mv)
{
    return (int16_t)((int32_t)mv - TEMP_OFFSET_MV);
}

uint8_t FireAlarm_MilliVoltToSmokePct(uint32_t mv)
{
    if (mv <= SMOKE_ZERO_MV) {
        return 0u;
    }
    if (mv >= SMOKE_FULL_MV) {
        return 100u;
    }
    return (uint8_t)(((mv - SMOKE_ZERO_MV) * 100u) / (SMOKE_FULL_MV - SMOKE_ZERO_MV));
}


static uint8_t sat_inc(uint8_t v)
{
    return (v < UINT8_MAX) ? (uint8_t)(v + 1u) : v;
}


static void monitor_update(SensorMonitor_t *m, bool valid, bool over)
{
    m->valid = valid;

    if (!valid) {
        m->valid_count    = 0u;
        m->invalid_count  = sat_inc(m->invalid_count);
        m->over_count     = 0u;
        m->over_threshold = false;
        if (m->invalid_count >= FAULT_CONFIRM_COUNT) {
            m->fault = true;
        }
        return;
    }

    m->invalid_count = 0u;
    if (m->fault) {
        m->valid_count = sat_inc(m->valid_count);
        if (m->valid_count >= FAULT_RECOVER_COUNT) {
            m->fault       = false;
            m->valid_count = 0u;
        }
    }

    if (m->fault) {
        m->over_count     = 0u;
        m->over_threshold = false;
        return;
    }

    m->over_threshold = over;
    m->over_count     = over ? sat_inc(m->over_count) : 0u;
}

/* ------------------------------------------------------------------------- */
/* Genel API                                                                 */
/* ------------------------------------------------------------------------- */
void FireAlarm_Init(FireAlarm_t *fa)
{
    memset(fa, 0, sizeof(*fa));
    fa->state = SYS_STATE_NORMAL;
}

void FireAlarm_Process(FireAlarm_t *fa, const SensorSample_t *sample)
{
    fa->temp_raw  = sample->temp_raw;
    fa->smoke_raw = sample->smoke_raw;

    /* --- Sicaklik --- */
    uint32_t t_mv    = FireAlarm_RawToMilliVolt(sample->temp_raw);
    bool     t_valid = sample->temp_read_ok &&
                       (t_mv >= TEMP_VALID_MIN_MV) && (t_mv <= TEMP_VALID_MAX_MV);
    if (t_valid) {
        fa->temp_dC = FireAlarm_MilliVoltToTempDC(t_mv);
    }
    monitor_update(&fa->temp, t_valid,
                   t_valid && (fa->temp_dC >= TEMP_ALARM_THRESHOLD_DC));

    /* --- Duman --- */
    uint32_t s_mv    = FireAlarm_RawToMilliVolt(sample->smoke_raw);
    bool     s_valid = sample->smoke_read_ok &&
                       (s_mv >= SMOKE_VALID_MIN_MV) && (s_mv <= SMOKE_VALID_MAX_MV);
    if (s_valid) {
        fa->smoke_pct = FireAlarm_MilliVoltToSmokePct(s_mv);
    }
    monitor_update(&fa->smoke, s_valid,
                   s_valid && (fa->smoke_pct >= SMOKE_ALARM_THRESHOLD_PCT));

    /* --- Durum karari --- */
    if (fa->state == SYS_STATE_ALARM) {
        return; /* Alarm kilitli: sadece reset ile cikilir */
    }

    if ((fa->temp.over_count  >= ALARM_CONFIRM_COUNT) ||
        (fa->smoke.over_count >= ALARM_CONFIRM_COUNT)) {
        fa->state = SYS_STATE_ALARM;
    } else if (fa->temp.fault || fa->smoke.fault) {
        fa->state = SYS_STATE_FAULT;
    } else {
        fa->state = SYS_STATE_NORMAL;
    }
}

bool FireAlarm_IsConditionActive(const FireAlarm_t *fa)
{

    bool temp_active  = fa->temp.valid && !fa->temp.fault &&
                        (fa->temp_dC >= TEMP_CLEAR_THRESHOLD_DC);
    bool smoke_active = fa->smoke.valid && !fa->smoke.fault &&
                        (fa->smoke_pct >= SMOKE_CLEAR_THRESHOLD_PCT);
    return temp_active || smoke_active;
}

ResetResult_t FireAlarm_RequestReset(FireAlarm_t *fa)
{
    if (fa->state != SYS_STATE_ALARM) {
        return RESET_NOT_IN_ALARM;
    }
    if (FireAlarm_IsConditionActive(fa)) {
        return RESET_REJECTED_ACTIVE;
    }

    /* Yeni alarm icin tekrar 3 ardisik asim gereksin. */
    fa->temp.over_count  = 0u;
    fa->smoke.over_count = 0u;
    fa->state = (fa->temp.fault || fa->smoke.fault) ? SYS_STATE_FAULT
                                                    : SYS_STATE_NORMAL;
    return RESET_ACCEPTED;
}

const char *FireAlarm_StateName(SystemState_t s)
{
    switch (s) {
    case SYS_STATE_NORMAL: return "NORMAL";
    case SYS_STATE_ALARM:  return "ALARM";
    case SYS_STATE_FAULT:  return "FAULT";
    default:               return "?";
    }
}
