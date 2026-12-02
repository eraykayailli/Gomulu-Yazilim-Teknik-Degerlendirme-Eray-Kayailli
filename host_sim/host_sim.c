/**
 * @file    host_sim.c
 * @brief   PC uzerinde (gcc) senaryo simulasyonu.
 *
 * Firmware'deki App_Loop ile ayni akisi kullanir: her "saniye" bir olcum
 * alinir, FireAlarm_Process cagrilir, UART'a gidecek satir ekrana basilir.
 * Her adimda beklenen durum kontrol edilir; uyusmazlik varsa cikis kodu 1.
 */
#include <stdio.h>
#include <stdlib.h>
#include "fire_alarm.h"
#include "sim_scenario.h"

static void print_status(uint32_t t, const FireAlarm_t *fa)
{
    int16_t  dC  = fa->temp_dC;
    unsigned abs = (unsigned)(dC < 0 ? -dC : dC);
    char temp_str[16];

    if (fa->temp.valid) {
        snprintf(temp_str, sizeof temp_str, "%s%u.%uC", dC < 0 ? "-" : "", abs / 10u, abs % 10u);
    } else {
        snprintf(temp_str, sizeof temp_str, "INVALID");
    }

    printf("[%3lus] TEMP=%-7s(raw=%4u) SMOKE=", (unsigned long)t, temp_str, fa->temp_raw);
    if (fa->smoke.valid) {
        printf("%3u%%   ", fa->smoke_pct);
    } else {
        printf("INVALID");
    }
    printf("(raw=%4u) STATE=%-6s CNT[T=%u S=%u] FLT[T=%d S=%d]\n",
           fa->smoke_raw, FireAlarm_StateName(fa->state),
           fa->temp.over_count, fa->smoke.over_count,
           fa->temp.fault, fa->smoke.fault);
}

static const char *reset_text(ResetResult_t r)
{
    switch (r) {
    case RESET_ACCEPTED:        return "ALARM RESET: kabul edildi";
    case RESET_REJECTED_ACTIVE: return "ALARM RESET: REDDEDILDI, alarm kosulu suruyor";
    default:                    return "ALARM RESET: sistem alarmda degil";
    }
}

int main(void)
{
    FireAlarm_t fa;
    FireAlarm_Init(&fa);
    int errors = 0;

    printf("=== Yangin Alarm Sistemi - PC simulasyonu ===\n");
    for (uint32_t i = 0; i < SimScenario_Length(); i++) {
        const SimStep_t *st = SimScenario_Get(i);

        SensorSample_t s = {
            .temp_raw      = SimScenario_MilliVoltToRaw(st->temp_mv),
            .smoke_raw     = SimScenario_MilliVoltToRaw(st->smoke_mv),
            .temp_read_ok  = true,
            .smoke_read_ok = true,
        };

        SystemState_t before = fa.state;
        FireAlarm_Process(&fa, &s);
        printf("        # %s\n", st->note);
        print_status(i + 1u, &fa);
        if (before != fa.state) {
            printf("        >>> DURUM DEGISTI: %s -> %s\n",
                   FireAlarm_StateName(before), FireAlarm_StateName(fa.state));
        }

        if (st->reset_press) {
            printf("        >>> BUTON BASILDI\n");
            /* Once reset, sonra yazdirma: C'de arguman degerlendirme sirasi
             * belirsiz oldugu icin ikisini ayni printf icinde yapmiyoruz. */
            ResetResult_t r = FireAlarm_RequestReset(&fa);
            printf("        >>> %s (durum=%s)\n", reset_text(r), FireAlarm_StateName(fa.state));
        }

        if (fa.state != st->expected) {
            printf("        !!! HATA: beklenen %s, olan %s\n",
                   FireAlarm_StateName(st->expected), FireAlarm_StateName(fa.state));
            errors++;
        }
    }

    printf("\n=== Senaryo sonucu: %s (%d hata) ===\n", errors ? "BASARISIZ" : "BASARILI", errors);
    return errors ? EXIT_FAILURE : EXIT_SUCCESS;
}
