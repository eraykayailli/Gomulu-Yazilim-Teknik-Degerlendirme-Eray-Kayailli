/**
 * @file    app.c
 * @brief   Uygulama katmani - fire_alarm mantigini donanima baglar.

 */
#include "app.h"
#include "main.h"
#include "app_config.h"
#include "fire_alarm.h"
#include "sensors.h"
#include "sim_scenario.h"

#include <stdio.h>
#include <string.h>
#include <stdbool.h>

static FireAlarm_t   s_alarm;
static volatile bool s_sample_due    = false;   /* ISR -> ana dongu */
static volatile bool s_reset_request = false;   /* ISR -> ana dongu */
static uint32_t      s_seconds       = 0u;

/* ------------------------------------------------------------------------- */
/* UART                                                                      */
/* ------------------------------------------------------------------------- */
static void uart_print(const char *s)
{
    (void)HAL_UART_Transmit(&huart2, (const uint8_t *)s, (uint16_t)strlen(s), 100u);
}


static void format_temp(char *buf, size_t len, const FireAlarm_t *fa)
{
    if (!fa->temp.valid)
    {
        (void)snprintf(buf, len, "INVALID");
        return;
    }
    int32_t  dC  = fa->temp_dC;
    uint32_t mag = (uint32_t)((dC < 0) ? -dC : dC);
    (void)snprintf(buf, len, "%s%lu.%luC", (dC < 0) ? "-" : "",
                   (unsigned long)(mag / 10u), (unsigned long)(mag % 10u));
}

static void report_status(void)
{
    char line[160];
    char temp[16];
    char smoke[12];

    format_temp(temp, sizeof temp, &s_alarm);
    if (s_alarm.smoke.valid)
    {
        (void)snprintf(smoke, sizeof smoke, "%u%%", s_alarm.smoke_pct);
    }
    else
    {
        (void)snprintf(smoke, sizeof smoke, "INVALID");
    }

    (void)snprintf(line, sizeof line,
                   "[%5lus] TEMP=%s(raw=%u) SMOKE=%s(raw=%u) STATE=%s CNT[T=%u S=%u] FLT[T=%u S=%u]\r\n",
                   (unsigned long)s_seconds,
                   temp, s_alarm.temp_raw,
                   smoke, s_alarm.smoke_raw,
                   FireAlarm_StateName(s_alarm.state),
                   s_alarm.temp.over_count, s_alarm.smoke.over_count,
                   (unsigned)s_alarm.temp.fault, (unsigned)s_alarm.smoke.fault);
    uart_print(line);
}

/* ------------------------------------------------------------------------- */
/* Cikislar                                                                  */
/* ------------------------------------------------------------------------- */
static void update_outputs(void)
{
    bool alarm = (s_alarm.state == SYS_STATE_ALARM);
    bool fault = s_alarm.temp.fault || s_alarm.smoke.fault;

    HAL_GPIO_WritePin(LED_ALARM_GPIO_Port, LED_ALARM_Pin, alarm ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(BUZZER_GPIO_Port,    BUZZER_Pin,    alarm ? GPIO_PIN_SET : GPIO_PIN_RESET);
    /* Ariza LED'i alarm sirasinda da yanar: operator iki bilgiyi birden gorur. */
    HAL_GPIO_WritePin(LED_FAULT_GPIO_Port, LED_FAULT_Pin, fault ? GPIO_PIN_SET : GPIO_PIN_RESET);
    /* Yesil LED: her sey yolunda (UART bagli olmasa bile durum karttan okunabilir). */
    HAL_GPIO_WritePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin,
                      (s_alarm.state == SYS_STATE_NORMAL) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}


static void handle_sample(void)
{
    SensorSample_t sample;
    bool           sim_reset = false;

#if SENSOR_SIMULATION
    const SimStep_t *st  = SimScenario_Next();
    sample.temp_raw      = SimScenario_MilliVoltToRaw(st->temp_mv);
    sample.smoke_raw     = SimScenario_MilliVoltToRaw(st->smoke_mv);
    sample.temp_read_ok  = true;
    sample.smoke_read_ok = true;
    sim_reset            = (SIM_AUTO_BUTTON != 0) && st->reset_press;
    uart_print("        # ");
    uart_print(st->note);
    uart_print("\r\n");
#else
    Sensors_Read(&sample);
#endif

    SystemState_t prev = s_alarm.state;
    s_seconds++;
    FireAlarm_Process(&s_alarm, &sample);
    update_outputs();
    report_status();

    if (prev != s_alarm.state)
    {
        char msg[64];
        (void)snprintf(msg, sizeof msg, ">>> STATE CHANGE: %s -> %s\r\n",
                       FireAlarm_StateName(prev), FireAlarm_StateName(s_alarm.state));
        uart_print(msg);
    }

    if (sim_reset)
    {
        uart_print(">>> (SIM) BUTTON PRESSED\r\n");
        s_reset_request = true;
    }
}

static void handle_reset(void)
{
    ResetResult_t r = FireAlarm_RequestReset(&s_alarm);
    update_outputs();

    switch (r)
    {
    case RESET_ACCEPTED:
        uart_print(">>> RESET ACCEPTED -> ");
        uart_print(FireAlarm_StateName(s_alarm.state));
        uart_print("\r\n");
        break;
    case RESET_REJECTED_ACTIVE:
        uart_print(">>> RESET REJECTED: alarm condition still active\r\n");
        break;
    default:
        uart_print(">>> RESET IGNORED: system not in alarm\r\n");
        break;
    }
}

/* ------------------------------------------------------------------------- */
/* Genel API                                                                 */
/* ------------------------------------------------------------------------- */
void App_Init(void)
{
    FireAlarm_Init(&s_alarm);
    update_outputs();

    uart_print("\r\n=== Fire Detection & Alarm Control System ===\r\n");
#if SENSOR_SIMULATION
    uart_print("Mode: SIMULATION (sensor data from sim_scenario.c)\r\n");
#else
    uart_print("Mode: ADC (PA1=smoke, PB0=temperature)\r\n");
#endif
    {
        char cfg[96];
        (void)snprintf(cfg, sizeof cfg,
                       "Thresholds: TEMP>=%d.%dC SMOKE>=%u%% confirm=%u samples\r\n\r\n",
                       TEMP_ALARM_THRESHOLD_DC / 10, TEMP_ALARM_THRESHOLD_DC % 10,
                       (unsigned)SMOKE_ALARM_THRESHOLD_PCT, (unsigned)ALARM_CONFIRM_COUNT);
        uart_print(cfg);
    }

    if (HAL_TIM_Base_Start_IT(&htim2) != HAL_OK)
    {
        Error_Handler();
    }
}

void App_Loop(void)
{
    if (s_sample_due)
    {
        s_sample_due = false;
        handle_sample();
    }

    if (s_reset_request)
    {
        s_reset_request = false;
        handle_reset();
    }

    /* Yapilacak is yoksa bir sonraki kesmeye kadar CPU'yu uyut (guc tasarrufu). */
    if (!s_sample_due && !s_reset_request)
    {
        __WFI();
    }
}


void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
    {
        s_sample_due = true;
    }
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    static uint32_t last_press_ms = 0u;

    if (GPIO_Pin == BTN_RESET_Pin)
    {
        uint32_t now = HAL_GetTick();
        if ((now - last_press_ms) >= BUTTON_DEBOUNCE_MS)   /* mekanik sicrama filtresi */
        {
            last_press_ms   = now;
            s_reset_request = true;
        }
    }
}
