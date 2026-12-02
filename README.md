# Yangın Algılama ve Alarm Kontrol Sistemi – STM32F411

STM32F411VET6 (**STM32F411E-DISCO**) üzerinde, analog **duman** ve **sıcaklık** sensörlerini ADC ile okuyan,
sistemin **NORMAL / ALARM / FAULT** durumunu belirleyen, LED ve buzzer'ı GPIO ile süren, değerleri UART'tan
raporlayan ve harici butonla alarm resetlemeyi destekleyen gömülü yazılım.

- **Dil / kütüphane:** C, STM32 HAL
- **Geliştirme ortamı:** STM32CubeIDE 1.19
- **Test:** Kart üzerinde çalıştırıldı ✅ · PC'de 37 birim testi + 34 adımlık senaryo ✅

<!-- Video linkini buraya ekle: -->
<!-- 🎥 **Demo videosu:** [Kart üzerinde çalışma](https://...) -->

---

## 1. Gereksinimlerin karşılanması

| Gereksinim | Çözüm | Dosya |
|---|---|---|
| Duman ve sıcaklık verisinin ADC ile okunması | ADC1 kanal 1 (PA1) ve kanal 8 (PB0), her okumada 8 örneğin ortalaması | `sensors.c` |
| Her 1 saniyede güncelleme | TIM2 güncelleme kesmesi, 1 Hz | `main.c`, `app.c` |
| Eşik değerlerine göre değerlendirme | Sıcaklık ≥ 57,0 °C veya duman ≥ %30 | `fire_alarm.c`, `app_config.h` |
| Normal / Alarm / Fault durumları | Durum makinesi, öncelik: ALARM > FAULT > NORMAL | `fire_alarm.c` |
| Yanlış alarm önleme: 3 ardışık ölçüm | Sensör başına ardışık aşım sayacı; eşik altı bir ölçüm sayacı sıfırlar | `fire_alarm.c` |
| Alarmda LED ve buzzer (GPIO) | Kırmızı LED (PD14) + buzzer çıkışı (PD15) | `app.c` |
| Kopukluk / geçersiz veri → Fault | Geçerli gerilim penceresi dışı veya ADC hatası, 3 ardışık ölçümde onay | `fire_alarm.c`, `sensors.c` |
| Değerlerin ve durumun UART ile gönderimi | USART2, 115200 8N1, her saniye bir satır + olay mesajları | `app.c` |
| Butonla alarm reseti, koşul sürüyorsa alarmda kalma | PA0 kesmesi + 200 ms debounce; koşul sürüyorsa reset reddedilir | `app.c`, `fire_alarm.c` |

---

## 2. Yazılım mimarisi

```
┌───────────────────────────────────────────────────────────┐
│ main.c        CubeMX üretimi: saat, çevre birimi init,      │
│               App_Init() ve while(1) { App_Loop(); }        │
├───────────────────────────────────────────────────────────┤
│ app.c         Uygulama: zamanlama bayrakları, LED/buzzer,   │
│               UART raporu, reset butonu                     │
├───────────────────────────┬───────────────────────────────┤
│ sensors.c  (HAL ADC)      │ sim_scenario.c (simüle veri)   │
├───────────────────────────┴───────────────────────────────┤
│ fire_alarm.c  Karar mantığı: durum makinesi, filtreler,     │
│               fault tespiti, reset. HAL çağrısı YOK.        │
└───────────────────────────────────────────────────────────┘
```

**Tasarım kararları**

- **Donanımdan bağımsız çekirdek:** `fire_alarm.c` hiçbir HAL fonksiyonu çağırmaz, sadece ham ADC değerlerini
  alıp durumu hesaplar. Bu sayede aynı dosya PC'de gcc ile birim testine tabi tutulabilir ve başka bir MCU'ya
  değişiklik yapmadan taşınabilir.
- **Kısa kesmeler:** TIM2 ve buton kesmeleri yalnızca `volatile` bir bayrak set eder. ADC okuma, hesaplama ve
  UART gönderimi ana döngüde yapılır; kesme içinde bloklayan çağrı yoktur.
- **Boşta uyku:** Yapılacak iş yokken `__WFI()` ile işlemci bir sonraki kesmeye kadar uyur.
- **Kayan nokta yok:** Sıcaklık 0,1 °C biriminde tamsayı (`int16_t`) tutulur.
- **Merkezi ayarlar:** Tüm eşik ve parametreler `app_config.h` içindedir; kodda sihirli sayı yoktur.

---

## 3. Durum makinesi

```mermaid
stateDiagram-v2
    [*] --> NORMAL
    NORMAL --> ALARM : eşik 3 ardışık ölçümde aşıldı
    NORMAL --> FAULT : sensör 3 ardışık geçersiz veri
    FAULT --> NORMAL : sensör 3 ardışık geçerli veri
    FAULT --> ALARM : sağlam sensör 3 ardışık eşik aştı
    ALARM --> ALARM : buton, koşul sürüyor (reset reddedilir)
    ALARM --> NORMAL : buton, koşul yok
    ALARM --> FAULT : buton, koşul yok, arıza sürüyor
```

- **ALARM kilitlidir:** Sensörler normale dönse bile sistem alarmda kalır; yalnızca butonla çıkılır.
- **ALARM, FAULT'tan önceliklidir:** Bir sensör arızalıyken diğeri yangın algılarsa alarm verilir.
- **FAULT kendiliğinden temizlenir:** Arızalı sensör 3 ardışık geçerli veri verince kalkar.
- **Reset sonrası:** Sayaçlar sıfırlanır; yeni alarm için yeniden 3 ardışık aşım gerekir.

---

## 4. Eşik değerleri

| Parametre | Değer | Gerekçe |
|---|---|---|
| Sıcaklık alarm eşiği | **57,0 °C** | EN 54-5 A1 sınıfı sabit sıcaklık dedektörlerinin tipik tepki sıcaklığı |
| Sıcaklık reset eşiği | 54,0 °C | Histerezis: eşik çevresinde salınan değer reset sonrası hemen yeniden alarm üretmez |
| Duman alarm eşiği | **%30** | Temiz hava ≈ %5–10 |
| Duman reset eşiği | %25 | Histerezis |
| Alarm onayı | 3 ardışık ölçüm (3 s) | Tek seferlik gürültüye karşı filtre |
| Fault onayı / çıkışı | 3 / 3 ardışık ölçüm | Tek bozuk ölçümle arıza bildirilmez |

### Sensör modelleri ve geçerli aralıklar

| Sensör | Kabul edilen model | Dönüşüm | Geçerli aralık |
|---|---|---|---|
| Sıcaklık (PB0) | TMP36 tipi: 500 mV + 10 mV/°C | `T [0,1 °C] = mV − 500` | 100–2000 mV (−40…150 °C) |
| Duman (PA1) | Analog çıkışlı (ör. MQ-2 + gerilim bölücü) | 300 mV = %0, 3000 mV = %100 | 150–3150 mV |

Normal çalışmada sensör çıkışı hiçbir zaman tam 0 V veya 3,3 V olmaz. Analog girişe konan ~100 kΩ pull-down
direnç sayesinde kopan kablo 0 V okunur ve geçerli aralığın dışına düşer → **FAULT**. VCC'ye kısa devre 3,3 V
okunur → **FAULT**. ADC zaman aşımı da geçersiz veri sayılır.

---

## 5. Donanım ve çevre birimi konfigürasyonu

### Pin tablosu (STM32F411E-DISCO)

| Pin | Kart üzerinde | İşlev | Mod |
|---|---|---|---|
| PA1 | P1 konnektörü | Duman sensörü | ADC1_IN1 |
| PB0 | P1 konnektörü | Sıcaklık sensörü | ADC1_IN8 |
| PA2 / PA3 | P1 konnektörü | USART2 TX / RX → USB-TTL çevirici | AF7 |
| PD12 | Yeşil LED (LD4) | NORMAL göstergesi | GPIO çıkış |
| PD13 | Turuncu LED (LD3) | Arıza (FAULT) göstergesi | GPIO çıkış |
| PD14 | Kırmızı LED (LD5) | Alarm göstergesi | GPIO çıkış |
| PD15 | Mavi LED (LD6) | Buzzer çıkışı (mavi LED buzzer durumunu gösterir) | GPIO çıkış |
| PA0 | Mavi buton (B1) | Alarm reset (aktif-yüksek) | EXTI0, yükselen kenar |

### Çevre birimleri

| Birim | Ayar |
|---|---|
| Saat | HSI 16 MHz → PLL (M=16, N=200, P=2) → **SYSCLK 100 MHz**; APB1 50 MHz, APB2 100 MHz |
| TIM2 | Timer saati 100 MHz; Prescaler 9999, Period 9999 → 100 MHz / 10 000 / 10 000 = **1 Hz** |
| ADC1 | 12 bit, tek dönüşüm, yazılım tetiklemeli; PCLK2/4 = 25 MHz; örnekleme 480 çevrim |
| USART2 | 115200 baud, 8 bit, parity yok, 1 stop bit |
| NVIC | TIM2 global kesmesi ve EXTI line0 kesmesi etkin |

> **Not:** Bu karttaki ST-LINK/V2'de sanal COM portu yoktur. UART çıktısı için 3,3 V USB-TTL çevirici
> kullanılır: çevirici **RX → PA2**, **TX → PA3**, **GND → GND**.
>
> Proje kart seçici (Board Selector) ile oluşturulduğundan `main.c` içinde kartın ses, USB ve MEMS pinlerine ait
> varsayılan GPIO ayarları da bulunur. Uygulama bu birimleri kullanmaz; kullanılan pinlerle çakışma yoktur.

### Durum göstergeleri

| Durum | Yeşil PD12 | Turuncu PD13 | Kırmızı PD14 | Mavi PD15 (buzzer) |
|---|:---:|:---:|:---:|:---:|
| NORMAL | ● | | | |
| FAULT | | ● | | |
| ALARM | | ● (arıza varsa) | ● | ● |

---

## 6. UART çıktısı

Terminal ayarı: **115200 baud, 8N1**. Her saniye bir satır gönderilir:

```
[   10s] TEMP=25.0C(raw=931) SMOKE=45%(raw=1880) STATE=ALARM CNT[T=0 S=3] FLT[T=0 S=0]
>>> STATE CHANGE: NORMAL -> ALARM
>>> RESET REJECTED: alarm condition still active
```

| Alan | Anlamı |
|---|---|
| `TEMP`, `SMOKE` | Fiziksel değer ve ham ADC değeri; geçersiz veride `INVALID` |
| `STATE` | Sistem durumu |
| `CNT[T S]` | Sıcaklık / duman için ardışık eşik aşım sayacı (3'te alarm) |
| `FLT[T S]` | Sensör arıza bayrakları (0 = sağlam, 1 = arızalı) |

Olay mesajları: `STATE CHANGE`, `RESET ACCEPTED`, `RESET REJECTED`, `RESET IGNORED`.

---

## 7. Çalıştırma

### A) Kart üzerinde (STM32CubeIDE)

1. *File → Import → General → Existing Projects into Workspace* → `firmware` klasörünü seç → **Finish**
2. *Project → Build Project*
3. Kartı ST-LINK USB'sinden bağla → *Run → Run As → STM32 C/C++ Application*
4. USB-TTL çeviricinin COM portunu 115200 baud ile bir terminalde aç.

**Çalışma modu** `firmware/Core/Inc/app_config.h` içinden seçilir:

| Ayar | Değer | Davranış |
|---|---|---|
| `SENSOR_SIMULATION` | 1 | Sensör verisi `sim_scenario.c` tablosundan gelir (34 s'lik senaryo, döngüsel) |
| | 0 | Gerçek ADC okuması (PA1, PB0) |
| `SIM_AUTO_BUTTON` | 1 | Simülasyonda reset butonuna senaryo da basar: donanımsız tam demo |
| | 0 | Reset yalnızca fiziksel mavi butonla yapılır |

### B) Bilgisayarda (donanım gerekmez)

Karar mantığı donanımdan bağımsız olduğu için PC'de gcc ile test edilebilir
(Linux/macOS veya Windows'ta MSYS2/MinGW):

```bash
cd host_sim
make test   # 10 test grubu, 37 kontrol
make sim    # 34 adımlık senaryo, her adımda beklenen durum doğrulanır
```

Senaryo sırayla şunları doğrular: tek seferlik sıçramada alarm olmaması, 2 aşımın yetmemesi, 3 ardışık
aşımda alarm, koşul sürerken resetin reddedilmesi, alarm kilidi, kabul edilen reset, sensör kopukluğunda
FAULT, arıza varken alarm önceliği, arızadan otomatik çıkış, histerezis nedeniyle reset reddi, VCC'ye kısa
devrede FAULT.

---

## 8. Test sonuçları

| Test | Sonuç |
|---|---|
| PC birim testleri (`make test`) | 37 / 37 başarılı |
| PC senaryo simülasyonu (`make sim`) | 34 / 34 adım beklenen durumda |
| Kart üzerinde simülasyon modu | Tüm durum geçişleri UART ve LED'lerden doğrulandı |
| Kart üzerinde fiziksel buton | Reddedilen, kabul edilen ve yok sayılan reset doğrulandı |
| Bellek kullanımı (`-Os`) | Flash ≈ 13,4 KB (%2,6), RAM ≈ 2,2 KB (%1,7) |

<!-- Ekran görüntülerini aşağıya ekle. Dosya adlarını docs/ klasöründekilerle aynı yaz. -->

### Kart üzerinde UART çıktısı: fiziksel butonla reset testi

![Fiziksel buton testi 1](docs/hw_manual_button_1.png)
![Fiziksel buton testi 2](docs/hw_manual_button_2.png)

### Kart üzerinde UART çıktısı: otomatik senaryo

![Otomatik senaryo 1](docs/hw_auto_demo_1.png)
![Otomatik senaryo 2](docs/hw_auto_demo_2.png)

---

## 9. Dosya yapısı

```
firmware/                         STM32CubeIDE projesi
  FireAlarm.ioc                   CubeMX çevre birimi konfigürasyonu
  Core/Inc/app_config.h           Eşik ve parametreler
  Core/Inc/fire_alarm.h           Karar mantığı arayüzü
  Core/Src/fire_alarm.c           Durum makinesi, filtreler, fault, reset
  Core/Src/sensors.c              ADC okuma
  Core/Src/sim_scenario.c         Simülasyon senaryosu
  Core/Src/app.c                  Uygulama katmanı
  Core/Src/main.c                 Başlangıç ve çevre birimi init (CubeMX)
  Core/Src/stm32f4xx_it.c         Kesme servis rutinleri
host_sim/                         PC testleri (birim test + senaryo)
docs/                             Ekran görüntüleri
```

---

## 10. Geliştirme önerileri

- ADC'nin TIM2 TRGO ile donanımsal tetiklenip DMA ile okunması
- UART gönderiminin DMA ile yapılması
- Bağımsız watchdog (IWDG) ile kilitlenmeye karşı koruma
- Sıcaklık artış hızı algılaması (EN 54-5 R sınıfı, °C/dk)
- Alarmda kesikli buzzer sinyali, arızada kısa bip
- Eşiklerin UART komutlarıyla değiştirilip Flash'a kaydedilmesi
