# Yangın Algılama ve Alarm Kontrol Sistemi (STM32)

STM32F411VET6 (STM32F411E-DISCO) üzerinde, analog **duman** ve **sıcaklık** sensörlerini ADC ile okuyup sistemin
**NORMAL / ALARM / FAULT** durumunu belirleyen, LED ve buzzer'ı GPIO ile süren, durumu UART'tan raporlayan ve
harici butonla alarm resetlemeyi destekleyen gömülü yazılım. STM32 HAL kütüphanesi ile C dilinde yazılmıştır.

> Donanım zorunlu değildir: `SENSOR_SIMULATION=1` modunda sensör verileri hazır bir senaryodan gelir.
> Ayrıca karar mantığı donanımdan bağımsız olduğu için **PC üzerinde gcc ile test edilebilir** (bkz. §7).

---

## 1. Gereksinim karşılama tablosu

| Gereksinim | Karşılandığı yer |
|---|---|
| Duman/sıcaklık verilerinin ADC ile okunması | `sensors.c` – ADC1 IN1 (PA1) / IN8 (PB0), 8 örnek ortalaması |
| Timer ile her 1 sn'de güncelleme | `main.c` `MX_TIM2_Init` (1 Hz) + `app.c` `HAL_TIM_PeriodElapsedCallback` |
| Eşik değerlerine göre değerlendirme | `fire_alarm.c` `FireAlarm_Process`, eşikler `app_config.h` |
| Normal / Alarm / Fault durumları | `SystemState_t`, öncelik ALARM > FAULT > NORMAL |
| Art arda 3 ölçümde aşım → alarm | `ALARM_CONFIRM_COUNT = 3`, sensör başına ayrı sayaç |
| Alarmda LED + buzzer (GPIO) | `app.c` `update_outputs` (PD14 kırmızı LED, PD15 buzzer, PD13 arıza LED'i, PD12 normal LED'i) |
| Kopukluk / geçersiz veri → Fault | Geçerli gerilim penceresi + ADC hata kontrolü, 3 ardışık onay |
| UART ile değer ve durum gönderimi | USART2 115200 8N1, her saniye bir satır + olay mesajları |
| Harici butonla alarm reseti | PA0 (B1) EXTI + 200 ms debounce |
| Koşul sürüyorsa alarmda kalma | `FireAlarm_RequestReset` → `RESET_REJECTED_ACTIVE` (histerezisli) |

---

## 2. Yazılım mimarisi

```
┌───────────────────────────────────────────────────────────────┐
│ main.c            HAL_Init, saat, MX_xxx_Init, while(1) App_Loop │
├───────────────────────────────────────────────────────────────┤
│ app.c             Zamanlama bayrakları, GPIO çıkışları, UART,   │
│                   buton, simülasyon/ADC seçimi                  │
├──────────────────────────────┬────────────────────────────────┤
│ sensors.c  (HAL ADC)         │ sim_scenario.c (test verisi)    │
├──────────────────────────────┴────────────────────────────────┤
│ fire_alarm.c      SAF C - durum makinesi, filtreler, fault,     │
│                   reset mantığı. HAL çağrısı YOK → PC'de test   │
└───────────────────────────────────────────────────────────────┘
```

**Tasarım kararları**

- **Katmanlı yapı:** Karar mantığı (`fire_alarm.c`) donanıma dokunmaz. Bu sayede birim testlenebilir, başka bir
  MCU'ya taşınabilir ve hatalar donanımdan bağımsız ayıklanabilir.
- **Kesmeler kısa tutulur:** TIM2 ve buton kesmeleri yalnızca `volatile` bir bayrak set eder. ADC okuma,
  hesaplama ve UART gönderimi ana döngüde yapılır. Kesme içinde bloklayan UART/ADC çağrısı yapılmaz.
- **Boşta uyku:** İş yokken `__WFI()` ile CPU bir sonraki kesmeye kadar uyur.
- **Kayan nokta yok:** Sıcaklık 0,1 °C biriminde tamsayı (`int16_t temp_dC`) tutulur. newlib-nano `printf`
  float desteklemediği için bu hem bellek hem de taşınabilirlik açısından avantajlıdır.
- **Sihirli sayı yok:** Tüm eşik ve parametreler `app_config.h` içindedir.

---

## 3. Durum makinesi

```mermaid
stateDiagram-v2
    [*] --> NORMAL
    NORMAL --> ALARM : sıcaklık VEYA duman eşiği\n3 ardışık ölçüm aşıldı
    NORMAL --> FAULT : bir sensör 3 ardışık\ngeçersiz veri verdi
    FAULT --> NORMAL : arızalı sensör 3 ardışık\ngeçerli veri verdi
    FAULT --> ALARM : sağlam sensör 3 ardışık\neşik aştı
    ALARM --> ALARM : buton + koşul sürüyor\n(reset reddedilir)
    ALARM --> NORMAL : buton + koşul yok
    ALARM --> FAULT : buton + koşul yok\n+ arıza devam ediyor
```

- **ALARM kilitlidir (latched):** Değerler normale dönse bile sistem alarmda kalır; yalnızca butonla çıkılır.
  Yangın panellerinde olayın gözden kaçmaması için standart davranıştır.
- **Öncelik ALARM > FAULT:** Bir sensör arızalıyken diğeri yangın tespit ederse alarm verilir.
- **FAULT otomatik temizlenir:** Sensör tekrar sağlıklı veri verdiğinde (3 ardışık) kendiliğinden kalkar.
- **Reset sonrası:** Sayaçlar sıfırlanır; yeni alarm için tekrar 3 ardışık aşım gerekir.

---

## 4. Eşik değerleri ve gerekçeleri

| Parametre | Değer | Gerekçe |
|---|---|---|
| Sıcaklık alarm eşiği | **57,0 °C** | EN 54-5 A1 sınıfı sabit sıcaklık dedektörlerinin tipik tepki sıcaklığı (54–65 °C) |
| Sıcaklık reset (histerezis) | 54,0 °C | Eşik etrafında salınan değerin reset sonrası hemen tekrar alarm üretmesini engeller |
| Duman alarm eşiği | **%30** | Normalize edilmiş duman seviyesi (temiz hava ≈ %5–10) |
| Duman reset (histerezis) | %25 | Aynı sebep |
| Alarm onayı | 3 ardışık ölçüm (3 sn) | Gereksinim; tek seferlik gürültü/sıçramaya karşı |
| Fault onayı / çıkışı | 3 / 3 ardışık ölçüm | Tek bir bozuk ölçümle gereksiz arıza bildirimi yapılmaz |

### Sensör modelleri ve geçerli aralıklar

| Sensör | Kabul edilen model | Dönüşüm | Geçerli pencere | Pencere dışı anlamı |
|---|---|---|---|---|
| Sıcaklık (**PB0**) | TMP36 tipi: 500 mV + 10 mV/°C | `T(0,1°C) = mV − 500` | 100–2000 mV (−40…150 °C) | < 100 mV: kablo kopuk / GND kısa; > 2000 mV: VCC kısa |
| Duman (**PA1**) | Analog çıkışlı (örn. MQ-2 + bölücü) | 300 mV = %0, 3000 mV = %100 | 150–3150 mV | Kopukluk / kısa devre |

**"Live-zero" yaklaşımı:** Normal çalışmada sensör çıkışı hiçbir zaman tam 0 V veya tam 3,3 V olmaz. Her analog girişe
~100 kΩ pull-down direnç konduğunda kablo koptuğunda giriş 0 V'a düşer ve geçerli pencerenin dışına çıkar → FAULT.
Ayrıca ADC zaman aşımı/HAL hatası da geçersiz veri sayılır.

---

## 5. Donanım ve çevre birimi konfigürasyonu (STM32F411E-DISCO)

Kart üzerinde başka bir donanıma bağlı pinler sensör/çıkış için kullanılmadı: PA4 = ses DAC'ı, PA5–PA7 = jiroskop (SPI1),
PC3 = mikrofon, PB6/PB9 = e-pusula (I2C1).

### Pin tablosu

| Pin | Kart üzerinde | İşlev | Mod |
|---|---|---|---|
| PA1 | P1 konnektörü | Duman sensörü | ADC1_IN1, analog |
| PB0 | P1 konnektörü | Sıcaklık sensörü | ADC1_IN8, analog |
| PA2 / PA3 | P1 konnektörü | USART2 TX / RX → harici USB-TTL çevirici | AF7 |
| PD12 | Yeşil LD4 | NORMAL durum göstergesi | Çıkış, push-pull |
| PD13 | Turuncu LD3 | Arıza (fault) LED'i | Çıkış, push-pull |
| PD14 | Kırmızı LD5 | Alarm LED'i | Çıkış, push-pull |
| PD15 | Mavi LD6 + P2 konnektörü | Buzzer (mavi LED buzzer'ın durumunu gösterir; harici aktif buzzer NPN transistörle bağlanır) | Çıkış, push-pull |
| PA0 | Mavi B1 butonu | Alarm reset (aktif-yüksek, kartta pull-down var) | EXTI0, yükselen kenar |

> **UART notu:** Bu karttaki ST-LINK/V2'de sanal COM portu yoktur. UART çıktısını görmek için 3,3 V
> USB-TTL çevirici (CP2102, CH340, FT232) kullanılır: çeviricinin **RX → PA2**, **TX → PA3**, **GND → GND**.
> Çevirici yoksa durum kart üzerindeki LED'lerden izlenebilir ve değişkenler STM32CubeIDE'nin
> *Live Expressions* penceresinden (ör. `s_alarm`) canlı okunabilir.

### Çevre birimleri

| Birim | Ayar |
|---|---|
| Saat | HSI 16 MHz → PLL (M=16, N=200, P=2) → **SYSCLK 100 MHz**, APB1 50 MHz, APB2 100 MHz, Flash 3 WS, VOS Scale 1 |
| ADC1 | 12 bit, tek kanal, yazılım tetiklemeli, ön bölücü PCLK2/4 (25 MHz), örnekleme 480 çevrim |
| TIM2 | Timer saati 100 MHz; Prescaler 9999, Period 9999 → 100 MHz / 10000 / 10000 = **1 Hz** güncelleme kesmesi |
| USART2 | 115200 baud, 8N1, akış kontrolü yok |
| NVIC | TIM2 öncelik 1, EXTI0 öncelik 2, SysTick (HAL) |

### LED'lerle durum okuma (UART olmadan)

| Durum | Yeşil PD12 | Turuncu PD13 | Kırmızı PD14 | Mavi PD15 (buzzer) |
|---|---|---|---|---|
| NORMAL | ● | | | |
| FAULT | | ● | | |
| ALARM | | (arıza varsa ●) | ● | ● |

---

## 6. UART çıktı formatı

Terminal: 115200 baud, 8N1 (PuTTY, Tera Term veya STM32CubeIDE konsolu).

```
=== Fire Detection & Alarm Control System ===
Mode: SIMULATION (sensor data from sim_scenario.c)
Thresholds: TEMP>=57.0C SMOKE>=30% confirm=3 samples

[    9s] TEMP=25.0C(raw=931) SMOKE=45%(raw=1880) STATE=NORMAL CNT[T=0 S=2] FLT[T=0 S=0]
[   10s] TEMP=25.0C(raw=931) SMOKE=45%(raw=1880) STATE=ALARM CNT[T=0 S=3] FLT[T=0 S=0]
>>> STATE CHANGE: NORMAL -> ALARM
>>> RESET REJECTED: alarm condition still active
```

`CNT` = ardışık eşik aşım sayaçları, `FLT` = sensör arıza bayrakları.

---

## 7. Derleme ve çalıştırma

### A) PC'de test (donanım gerekmez)

```bash
cd host_sim
make test     # 10 test grubu, 37 kontrol
make sim      # 34 adımlık senaryo: her adımda beklenen durum doğrulanır
```

Simülasyon senaryosu sırayla şunları gösterir: tek seferlik sıçramanın alarm üretmemesi, 2 aşımın yetmemesi,
3 ardışık duman → ALARM, koşul sürerken reset reddi, alarm kilidi, kabul edilen reset, sensör kopukluğu → FAULT,
arıza varken alarm önceliği, sensörün geri gelmesi, histerezis nedeniyle reset reddi, VCC kısa devresi → FAULT.

### B) STM32CubeIDE ile

1. *File → New → STM32 Project → Board Selector → STM32F411E-DISCO*. "Initialize all peripherals with
   their default mode?" sorusuna **No** de (aksi halde jiroskop, ses, USB gibi gereksiz birimler açılır).
2. `.ioc` dosyasında §5'teki ayarları yap (ADC1 IN1 + IN8, TIM2 + global interrupt, USART2 asenkron,
   PD12–PD15 GPIO_Output, PA0 GPIO_EXTI0 + EXTI line0 interrupt, saat 100 MHz) ve *Generate Code*.
3. Bu depodaki `firmware/Core/Inc` ve `firmware/Core/Src` dosyalarını projedeki `Core/` altına kopyala
   (`syscalls.c` ve `system_stm32f4xx.c` hariç, IDE bunları zaten üretir).
4. Simülasyon için `app_config.h` içinde `SENSOR_SIMULATION` 1, gerçek sensörler için 0.
5. *Build* → *Run*. Terminali USB-TTL çeviricinin COM portuna 115200 baud ile bağla.

### C) Komut satırından (arm-none-eabi-gcc)

```bash
cd firmware
./get_drivers.sh      # ST HAL + CMSIS'i indirir (bir kez)
make SIM=1            # simülasyon modu   → build/fire_alarm.elf / .bin
make SIM=0            # gerçek ADC modu
make flash            # st-flash ile yükleme
```

Doğrulanmış derleme sonucu (arm-none-eabi-gcc 15.2, `-Os`): Flash ≈ 13 KB (%2,5), RAM ≈ 2,2 KB (%1,7),
uygulama kodunda derleyici uyarısı yok (`-Wall -Wextra`).

---

## 8. Dosya yapısı

```
firmware/
  Core/Inc/app_config.h        Tüm eşik ve parametreler
  Core/Inc/fire_alarm.h        Karar mantığı arayüzü
  Core/Src/fire_alarm.c        Durum makinesi, filtreler, fault, reset (donanımdan bağımsız)
  Core/Src/sensors.c           ADC okuma (HAL)
  Core/Src/sim_scenario.c      Donanımsız test senaryosu
  Core/Src/app.c               Uygulama: zamanlama, GPIO, UART, buton
  Core/Src/main.c              CubeMX yapısında başlangıç ve çevre birimi init
  Core/Src/stm32f4xx_it.c      Kesme vektörleri
  Core/Src/stm32f4xx_hal_msp.c Pin/saat/NVIC alt seviye ayarları
  Core/Startup/                Başlangıç (startup) dosyası
  STM32F411VETX_FLASH.ld       Linker script
  Makefile, get_drivers.sh
host_sim/
  test_fire_alarm.c            Birim testleri
  host_sim.c                   Senaryo simülasyonu
```

---

## 9. Geliştirme önerileri

- ADC'yi TIM2 TRGO ile donanımsal tetikleyip DMA ile okumak (CPU yükü sıfıra yakın).
- UART gönderimini DMA/kesme tabanlı yapıp ana döngüyü hiç bloklamamak.
- Bağımsız watchdog (IWDG): yazılım kilitlenirse sistemin kendini yeniden başlatması (yangın sistemleri için önemli).
- Sıcaklık artış hızı (rate-of-rise, °C/dk) algılaması (EN 54-5 R sınıfı).
- Alarm sırasında buzzer'ı kesikli (ör. 1 Hz) sürmek, fault için kısa bip.
- Eşiklerin UART komutlarıyla çalışma anında değiştirilip Flash'a kaydedilmesi.
