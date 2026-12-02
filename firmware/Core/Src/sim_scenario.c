/**
 * @file    sim_scenario.c
 * @brief   Her satir = 1 saniyelik olcum. Tum gereksinimleri sirayla gosterir.
 *

 */
#include "sim_scenario.h"
#include "app_config.h"

#define N SYS_STATE_NORMAL
#define A SYS_STATE_ALARM
#define F SYS_STATE_FAULT

static const SimStep_t s_steps[] = {
    {  750,  570, false, N, "Normal ortam: 25.0C, %10 duman" },
    {  750,  570, false, N, "Normal ortam" },
    { 1200,  570, false, N, "Tek seferlik sicaklik sicramasi (sayac=1)" },
    {  750,  570, false, N, "Normale dondu -> sayac sifirlandi, YANLIS ALARM YOK" },
    { 1200,  570, false, N, "Sicaklik esik ustu (sayac=1)" },
    { 1200,  570, false, N, "Sicaklik esik ustu (sayac=2)" },
    {  750,  570, false, N, "Normale dondu -> 2 asim alarm icin yetmez" },
    {  750, 1515, false, N, "Duman %45 (sayac=1)" },
    {  750, 1515, false, N, "Duman %45 (sayac=2)" },
    {  750, 1515, false, A, "Duman %45 (sayac=3) -> ALARM" },
    {  750, 1515, true,  A, "Buton: duman suruyor -> RESET REDDEDILIR" },
    {  750,  570, false, A, "Duman bitti ama alarm kilitli" },
    {  750,  570, true,  N, "Buton: kosul yok -> RESET KABUL, NORMAL" },
    {    0,  570, false, N, "Sicaklik sensoru kopuk (gecersiz=1)" },
    {    0,  570, false, N, "Sicaklik sensoru kopuk (gecersiz=2)" },
    {    0,  570, false, F, "Sicaklik sensoru kopuk (gecersiz=3) -> FAULT" },
    {    0, 1515, false, F, "Sicaklik arizali, duman %45 (sayac=1)" },
    {    0, 1515, false, F, "Sicaklik arizali, duman %45 (sayac=2)" },
    {    0, 1515, false, A, "Ariza varken bile duman -> ALARM (oncelik)" },
    {    0,  570, true,  F, "Buton: duman yok -> reset kabul, ariza suruyor -> FAULT" },
    {  750,  570, false, F, "Sensor geri geldi (gecerli=1)" },
    {  750,  570, false, F, "Sensor geri geldi (gecerli=2)" },
    {  750,  570, false, N, "Sensor geri geldi (gecerli=3) -> NORMAL" },
    { 1300,  570, false, N, "Sicaklik 80C (sayac=1)" },
    { 1300,  570, false, N, "Sicaklik 80C (sayac=2)" },
    { 1300,  570, false, A, "Sicaklik 80C (sayac=3) -> ALARM" },
    { 1050,  570, true,  A, "55C: esik altinda ama histerezis ustu -> RESET REDDEDILIR" },
    {  750,  570, true,  N, "25C: Buton -> RESET KABUL" },
    { 3300,  570, false, N, "Sicaklik hatti VCC'ye kisa (gecersiz=1)" },
    { 3300,  570, false, N, "Sicaklik hatti VCC'ye kisa (gecersiz=2)" },
    { 3300,  570, false, F, "Sicaklik hatti VCC'ye kisa (gecersiz=3) -> FAULT" },
    {  750,  570, false, F, "Duzeldi (gecerli=1)" },
    {  750,  570, false, F, "Duzeldi (gecerli=2)" },
    {  750,  570, false, N, "Duzeldi (gecerli=3) -> NORMAL. Senaryo basa sarar." },
};

#undef N
#undef A
#undef F

static uint32_t s_index = 0u;

uint16_t SimScenario_MilliVoltToRaw(uint16_t mv)
{
    if (mv >= ADC_VREF_MV) {
        return (uint16_t)ADC_MAX_RAW;
    }
    return (uint16_t)(((uint32_t)mv * ADC_MAX_RAW + ADC_VREF_MV / 2u) / ADC_VREF_MV);
}

uint32_t SimScenario_Length(void)
{
    return (uint32_t)(sizeof(s_steps) / sizeof(s_steps[0]));
}

const SimStep_t *SimScenario_Get(uint32_t index)
{
    return &s_steps[index % SimScenario_Length()];
}

const SimStep_t *SimScenario_Next(void)
{
    const SimStep_t *st = &s_steps[s_index];
    s_index = (s_index + 1u) % SimScenario_Length();
    return st;
}
