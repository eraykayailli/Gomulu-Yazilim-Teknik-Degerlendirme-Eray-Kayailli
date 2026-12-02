/**
 * @file    sensors.c
 * @brief   ADC1 ile sensor okuma.

 */
#include "sensors.h"
#include "main.h"
#include "app_config.h"

static bool adc_read_channel(uint32_t channel, uint16_t *out)
{
    ADC_ChannelConfTypeDef cfg = {0};
    uint32_t sum = 0u;

    cfg.Channel      = channel;
    cfg.Rank         = 1;
    cfg.SamplingTime = ADC_SAMPLETIME_480CYCLES;  /* Yuksek empedansli sensorler icin uzun ornekleme */
    if (HAL_ADC_ConfigChannel(&hadc1, &cfg) != HAL_OK)
    {
        return false;
    }

    for (uint32_t i = 0u; i < ADC_OVERSAMPLE_COUNT; i++)
    {
        if (HAL_ADC_Start(&hadc1) != HAL_OK)
        {
            return false;
        }
        if (HAL_ADC_PollForConversion(&hadc1, ADC_POLL_TIMEOUT_MS) != HAL_OK)
        {
            (void)HAL_ADC_Stop(&hadc1);
            return false;
        }
        sum += HAL_ADC_GetValue(&hadc1);
    }
    (void)HAL_ADC_Stop(&hadc1);

    *out = (uint16_t)(sum / ADC_OVERSAMPLE_COUNT);
    return true;
}

void Sensors_Read(SensorSample_t *out)
{
    out->smoke_read_ok = adc_read_channel(SMOKE_ADC_CHANNEL, &out->smoke_raw);
    out->temp_read_ok  = adc_read_channel(TEMP_ADC_CHANNEL,  &out->temp_raw);

    if (!out->smoke_read_ok) { out->smoke_raw = 0u; }
    if (!out->temp_read_ok)  { out->temp_raw  = 0u; }
}
