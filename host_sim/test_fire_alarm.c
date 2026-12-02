/**
 * @file    test_fire_alarm.c
 * @brief   fire_alarm.c icin birim testleri (harici kutuphane gerektirmez).
 */
#include <stdio.h>
#include <stdlib.h>
#include "fire_alarm.h"
#include "sim_scenario.h"
#include "app_config.h"

static int g_fail = 0, g_pass = 0;

#define CHECK(cond) do { \
    if (cond) { g_pass++; } \
    else { g_fail++; printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static SensorSample_t mk(uint16_t t_mv, uint16_t s_mv)
{
    SensorSample_t s = { SimScenario_MilliVoltToRaw(t_mv), SimScenario_MilliVoltToRaw(s_mv), true, true };
    return s;
}

static void feed(FireAlarm_t *fa, uint16_t t_mv, uint16_t s_mv, int n)
{
    SensorSample_t s = mk(t_mv, s_mv);
    for (int i = 0; i < n; i++) FireAlarm_Process(fa, &s);
}

#define T_NORM   750   /* 25 C  */
#define T_HOT   1200   /* 70 C  */
#define S_NORM   570   /* %10   */
#define S_HIGH  1515   /* %45   */

static void test_conversions(void)
{
    printf("test_conversions\n");
    CHECK(FireAlarm_RawToMilliVolt(0) == 0);
    CHECK(FireAlarm_RawToMilliVolt(4095) == 3300);
    CHECK(FireAlarm_RawToMilliVolt(5000) == 3300);           /* tasma korumasi */
    CHECK(FireAlarm_MilliVoltToTempDC(750) == 250);
    CHECK(FireAlarm_MilliVoltToTempDC(100) == -400);
    CHECK(FireAlarm_MilliVoltToSmokePct(300) == 0);
    CHECK(FireAlarm_MilliVoltToSmokePct(3000) == 100);
    CHECK(FireAlarm_MilliVoltToSmokePct(1650) == 50);
}

static void test_alarm_requires_three_consecutive(void)
{
    printf("test_alarm_requires_three_consecutive\n");
    FireAlarm_t fa; FireAlarm_Init(&fa);
    feed(&fa, T_HOT, S_NORM, 2);
    CHECK(fa.state == SYS_STATE_NORMAL);
    feed(&fa, T_NORM, S_NORM, 1);               /* zincir kirildi */
    feed(&fa, T_HOT, S_NORM, 2);
    CHECK(fa.state == SYS_STATE_NORMAL);
    feed(&fa, T_HOT, S_NORM, 1);                /* 3. ardisik */
    CHECK(fa.state == SYS_STATE_ALARM);
}

static void test_threshold_boundary(void)
{
    printf("test_threshold_boundary\n");
    FireAlarm_t fa; FireAlarm_Init(&fa);
    feed(&fa, 500 + TEMP_ALARM_THRESHOLD_DC - 1, S_NORM, 10);   /* 56.9 C */
    CHECK(fa.state == SYS_STATE_NORMAL);
    feed(&fa, 500 + TEMP_ALARM_THRESHOLD_DC, S_NORM, 3);        /* 57.0 C */
    CHECK(fa.state == SYS_STATE_ALARM);
}

static void test_alarm_latched_and_reset(void)
{
    printf("test_alarm_latched_and_reset\n");
    FireAlarm_t fa; FireAlarm_Init(&fa);
    feed(&fa, T_NORM, S_HIGH, 3);
    CHECK(fa.state == SYS_STATE_ALARM);
    CHECK(FireAlarm_RequestReset(&fa) == RESET_REJECTED_ACTIVE);
    CHECK(fa.state == SYS_STATE_ALARM);
    feed(&fa, T_NORM, S_NORM, 5);
    CHECK(fa.state == SYS_STATE_ALARM);         /* kilitli */
    CHECK(FireAlarm_RequestReset(&fa) == RESET_ACCEPTED);
    CHECK(fa.state == SYS_STATE_NORMAL);
    CHECK(FireAlarm_RequestReset(&fa) == RESET_NOT_IN_ALARM);
}

static void test_reset_hysteresis(void)
{
    printf("test_reset_hysteresis\n");
    FireAlarm_t fa; FireAlarm_Init(&fa);
    feed(&fa, T_HOT, S_NORM, 3);
    feed(&fa, 1050, S_NORM, 1);                 /* 55 C: esik alti, histerezis ustu */
    CHECK(FireAlarm_RequestReset(&fa) == RESET_REJECTED_ACTIVE);
    feed(&fa, 1030, S_NORM, 1);                 /* 53 C */
    CHECK(FireAlarm_RequestReset(&fa) == RESET_ACCEPTED);
}

static void test_fault_open_and_recovery(void)
{
    printf("test_fault_open_and_recovery\n");
    FireAlarm_t fa; FireAlarm_Init(&fa);
    feed(&fa, 0, S_NORM, 2);
    CHECK(fa.state == SYS_STATE_NORMAL);        /* tek/iki gecersiz -> henuz fault yok */
    feed(&fa, 0, S_NORM, 1);
    CHECK(fa.state == SYS_STATE_FAULT);
    CHECK(fa.temp.fault && !fa.smoke.fault);
    feed(&fa, T_NORM, S_NORM, 2);
    CHECK(fa.state == SYS_STATE_FAULT);
    feed(&fa, T_NORM, S_NORM, 1);
    CHECK(fa.state == SYS_STATE_NORMAL);
}

static void test_fault_short_and_adc_error(void)
{
    printf("test_fault_short_and_adc_error\n");
    FireAlarm_t fa; FireAlarm_Init(&fa);
    feed(&fa, T_NORM, 3300, 3);                 /* duman hatti VCC'ye kisa */
    CHECK(fa.state == SYS_STATE_FAULT && fa.smoke.fault);

    FireAlarm_Init(&fa);
    SensorSample_t s = mk(T_NORM, S_NORM);
    s.temp_read_ok = false;                     /* ADC timeout */
    for (int i = 0; i < 3; i++) FireAlarm_Process(&fa, &s);
    CHECK(fa.state == SYS_STATE_FAULT && fa.temp.fault);
}

static void test_alarm_priority_over_fault(void)
{
    printf("test_alarm_priority_over_fault\n");
    FireAlarm_t fa; FireAlarm_Init(&fa);
    feed(&fa, 0, S_NORM, 3);
    CHECK(fa.state == SYS_STATE_FAULT);
    feed(&fa, 0, S_HIGH, 3);
    CHECK(fa.state == SYS_STATE_ALARM);
    feed(&fa, 0, S_NORM, 1);
    CHECK(FireAlarm_RequestReset(&fa) == RESET_ACCEPTED);
    CHECK(fa.state == SYS_STATE_FAULT);         /* ariza hala var */
}

static void test_invalid_breaks_alarm_chain(void)
{
    printf("test_invalid_breaks_alarm_chain\n");
    FireAlarm_t fa; FireAlarm_Init(&fa);
    feed(&fa, T_HOT, S_NORM, 2);
    feed(&fa, 0, S_NORM, 1);                    /* gecersiz olcum zinciri kirar */
    feed(&fa, T_HOT, S_NORM, 2);
    CHECK(fa.state == SYS_STATE_NORMAL);
}

static void test_alarm_after_reset_needs_three_again(void)
{
    printf("test_alarm_after_reset_needs_three_again\n");
    FireAlarm_t fa; FireAlarm_Init(&fa);
    feed(&fa, T_HOT, S_NORM, 3);
    feed(&fa, T_NORM, S_NORM, 1);
    CHECK(FireAlarm_RequestReset(&fa) == RESET_ACCEPTED);
    feed(&fa, T_HOT, S_NORM, 2);
    CHECK(fa.state == SYS_STATE_NORMAL);
    feed(&fa, T_HOT, S_NORM, 1);
    CHECK(fa.state == SYS_STATE_ALARM);
}

int main(void)
{
    test_conversions();
    test_alarm_requires_three_consecutive();
    test_threshold_boundary();
    test_alarm_latched_and_reset();
    test_reset_hysteresis();
    test_fault_open_and_recovery();
    test_fault_short_and_adc_error();
    test_alarm_priority_over_fault();
    test_invalid_breaks_alarm_chain();
    test_alarm_after_reset_needs_three_again();

    printf("\nSonuc: %d basarili, %d basarisiz\n", g_pass, g_fail);
    return g_fail ? EXIT_FAILURE : EXIT_SUCCESS;
}
