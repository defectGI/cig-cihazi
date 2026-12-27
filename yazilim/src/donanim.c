// donanim.c — çevre birimlerinin kurulumu.
#include "stm32g4xx_hal.h"
#include "donanim.h"
#include "ayarlar.h"
#include <string.h>

static ADC_HandleTypeDef a1, a2;
static DMA_HandleTypeDef d1, d2, d3;
static I2C_HandleTypeDef i2;

// DMA burayı durmadan doldurur: ilk yarı dolunca bir kesme, ikinci yarı dolunca bir kesme.
// Biz bir yarıyı işlerken o diğerini yazar, hiç örnek kaçmaz.
#define YARI (3 * BLOK_ORNEK)
static uint16_t b1[2 * YARI], b2[2 * YARI];

static volatile adc_mod_t mod;
static volatile int top_n;  // adc_ortala için geri sayım
static float top_lo[3], top_mon;

void SysTick_Handler(void) { HAL_IncTick(); }

uint32_t ms(void) { return HAL_GetTick(); }

// Bekçi köpeği (IWDG): kendi osilatörü var, program ne halde olursa olsun sayar. Bütün döngüler uyu() ya da bekle()
// çağırdığı için burada sıfırlıyoruz; 8 saniye kimse sıfırlamazsa çip baştan başlar.
// Bir kez başlayınca durdurulamaz: USB yükleme moduna geçişten SONRA başlatılmalı, yoksa yüklemeyi yarıda keser.
void nobetci_baslat(void) {
    IWDG->KR = 0xCCCC;  // başla
    IWDG->KR = 0x5555;  // ayar kilidini aç
    IWDG->PR = 4;  // 32 kHz / 64 = 500 Hz
    IWDG->RLR = 4095;  // 4095 / 500 = 8.2 sn
    IWDG->KR = 0xAAAA;
}

void uyu(void) {
    IWDG->KR = 0xAAAA;  // başlatılmadıysa etkisi yok
    __WFI();
}

void bekle(uint32_t m) {
    uint32_t t = HAL_GetTick();
    while (HAL_GetTick() - t < m)
        uyu();
}

// 24 MHz kristal -> /6 = 4 MHz -> x85 = 340 MHz -> /2 = 170 MHz
static bool saat_kur(void) {
    RCC_OscInitTypeDef o = {0};
    RCC_ClkInitTypeDef c = {0};
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);
    o.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    o.HSEState = RCC_HSE_ON;
    o.PLL.PLLState = RCC_PLL_ON;
    o.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    o.PLL.PLLM = RCC_PLLM_DIV6;
    o.PLL.PLLN = 85;
    o.PLL.PLLP = RCC_PLLP_DIV2;
    o.PLL.PLLQ = RCC_PLLQ_DIV2;
    o.PLL.PLLR = RCC_PLLR_DIV2;
    bool kristal = HAL_RCC_OscConfig(&o) == HAL_OK;
    if (!kristal) {  // kristal yoksa iç osilatörle aç ki ekrana hatayı yazabilelim (yayın için yeterince hassas değil)
        memset(&o, 0, sizeof o);
        o.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        o.HSIState = RCC_HSI_ON;
        o.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        o.PLL.PLLState = RCC_PLL_ON;
        o.PLL.PLLSource = RCC_PLLSOURCE_HSI;
        o.PLL.PLLM = RCC_PLLM_DIV4;
        o.PLL.PLLN = 85;
        o.PLL.PLLP = RCC_PLLP_DIV2;
        o.PLL.PLLQ = RCC_PLLQ_DIV2;
        o.PLL.PLLR = RCC_PLLR_DIV2;
        HAL_RCC_OscConfig(&o);
    }
    c.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    c.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    c.APB1CLKDivider = RCC_HCLK_DIV1;
    c.APB2CLKDivider = RCC_HCLK_DIV1;
    c.AHBCLKDivider = RCC_SYSCLK_DIV2;
    HAL_RCC_ClockConfig(&c, FLASH_LATENCY_4);
    HAL_Delay(1);  // 170 MHz'e iki adımda çık (ST böyle istiyor)
    c.AHBCLKDivider = RCC_SYSCLK_DIV1;
    HAL_RCC_ClockConfig(&c, FLASH_LATENCY_4);
    return kristal;
}

static void bacak(GPIO_TypeDef *p, uint32_t n, uint32_t m, uint32_t pull, uint32_t af) {
    GPIO_InitTypeDef g = {0};
    g.Pin = n;
    g.Mode = m;
    g.Pull = pull;
    g.Alternate = af;
    g.Speed = (m == GPIO_MODE_AF_PP) ? GPIO_SPEED_FREQ_HIGH : GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(p, &g);
}

static void yaz(GPIO_TypeDef *p, uint32_t n, int v) { HAL_GPIO_WritePin(p, n, v ? GPIO_PIN_SET : GPIO_PIN_RESET); }

static void gpio_kur(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    HAL_PWREx_DisableUCPDDeadBattery();  // PB4/PB6'daki USB-PD dirençlerini kapat, biz normal çıkış olarak kullanıyoruz
    kod_yaz(0, 0, 0);
    yaz(GPIOB, GPIO_PIN_2, 0);
    bacak(GPIOB,
          GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 |
              GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15,
          GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, 0);
    bacak(GPIOC, GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL, 0);
    bacak(GPIOA, GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7,
          GPIO_MODE_ANALOG, GPIO_NOPULL, 0);
    bacak(GPIOA, GPIO_PIN_10 | GPIO_PIN_15, GPIO_MODE_INPUT, GPIO_PULLUP,
          0);  // yan kolun sensörü ve tuş: etkinken 0 okunur
}

// ------------------------------------------------------------------ Zamanlayıcılar
static void timer_kur(void) {
    __HAL_RCC_TIM3_CLK_ENABLE();
    __HAL_RCC_TIM6_CLK_ENABLE();
    __HAL_RCC_TIM2_CLK_ENABLE();
    // TIM3: 372'de bir tur = 456 989 Hz.  CH3 = yayın (PB0), CH4 = test sinyali (PB1)
    // PWM: sayaç < CCR iken çıkış 1.  Karttaki 74AC04 sinyali ters çevirdiği için CH3'te CCR > 372 -> hep 1 -> antende 0 V.
    TIM3->PSC = 0;
    TIM3->ARR = TASIYICI_BOLEN - 1;
    TIM3->CCMR2 = (6u << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE | (6u << TIM_CCMR2_OC4M_Pos) | TIM_CCMR2_OC4PE;
    TIM3->CCR3 = TASIYICI_BOLEN + 50;
    TIM3->CCR4 = 0;
    TIM3->CCER = TIM_CCER_CC3E | TIM_CCER_CC4E;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
    bacak(GPIOB, GPIO_PIN_0 | GPIO_PIN_1, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_AF2_TIM3);
    // TIM6: 465'te bir tur, her turda ADC'lere "ölç" der
    TIM6->PSC = 0;
    TIM6->ARR = ORNEK_BOLEN - 1;
    TIM6->CR2 = (2u << TIM_CR2_MMS_Pos);
    TIM6->EGR = TIM_EGR_UG;
    // TIM2: buzzer (PB10), 1 MHz'lik adım
    TIM2->PSC = 170 - 1;
    TIM2->ARR = 370;
    TIM2->CCMR2 = (6u << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE;
    TIM2->CCR3 = 0;
    TIM2->CCER = TIM_CCER_CC3E;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
    bacak(GPIOB, GPIO_PIN_10, GPIO_MODE_AF_PP, GPIO_NOPULL, GPIO_AF1_TIM2);
}

// CCR hiç ulaşılmayan bir sayıysa yayın yok
void tx_guc(int n) {
    if (n > 40)
        n = 40;
    TIM3->CCR3 = n > 0 ? TASIYICI_BOLEN - n : TASIYICI_BOLEN + 50;
}

// Yayın frekansını birkaç Hz kaydır.  Bölücü tam sayı: 372 yerine 371 yazsak frekans 1228 Hz birden zıplar, çok fazla.
// Çözüm: her M turdan BİRİNİ 1 saat kısa (ya da uzun) yap. Ortalama kayma 1228/M Hz olur.
//     örnek: +31 Hz istiyoruz  ->  M = 1228/31 ≈ 40:  39 tur 372, 1 tur 371
// Tur uzunluklarını bir tabloya yazıyoruz, DMA her turun sonunda sıradakini ARR'ye koyuyor. İşlemci hiç uğraşmıyor.
static uint16_t tur[160];

void tx_frekans(int hz) {  // hz: 457 000'den fark. Yayın bitince tx_frekans_sabit() çağır
    float f = hz + TASIYICI_FARK, a = f < 0 ? -f : f;
    tx_frekans_sabit();
    if (a < 8)
        return;
    int M = (int)(TASIYICI_HZ / TASIYICI_BOLEN / a + 0.5f);
    if (M > 160)
        M = 160;
    for (int i = 0; i < M; i++)
        tur[i] = TASIYICI_BOLEN - 1;
    tur[0] = f > 0 ? TASIYICI_BOLEN - 2 : TASIYICI_BOLEN;
    HAL_DMA_Start(&d3, (uint32_t)tur, (uint32_t)&TIM3->ARR, M);
    TIM3->DIER = TIM_DIER_UDE;
}

void tx_frekans_sabit(void) {
    TIM3->DIER = 0;
    HAL_DMA_Abort(&d3);
    TIM3->ARR = TASIYICI_BOLEN - 1;
}

void test_sinyali(bool ac) { TIM3->CCR4 = ac ? TASIYICI_BOLEN / 2 : 0; }

void anten_alici(bool ac) { yaz(GPIOB, GPIO_PIN_2, ac); }

// Yayının darbeleri arasında 0.9 saniye boş geçiyor, pil ömrünü o belirliyor. İşlemci bu arada kristalle (24 MHz) uyur.
// Milisaniye sayacı iki hızda da doğru işlesin diye geçişi tam bir milisaniye sınırında yapıyoruz; ritim kaymaz.
#define BOSTA_KAPALI_1 (RCC_APB1ENR1_TIM2EN | RCC_APB1ENR1_TIM3EN | RCC_APB1ENR1_TIM6EN | RCC_APB1ENR1_I2C2EN)

void guc_tasarruf(bool ac) {
    static bool yavas;
    if (ac == yavas)
        return;
    yavas = ac;
    uint32_t t = HAL_GetTick();
    while (HAL_GetTick() == t)
        ;
    __disable_irq();
    if (ac) {
        TIM3->CR1 &= ~TIM_CR1_CEN;  // çıkış son halinde (antende 0 V) kalır
        RCC->APB1ENR1 &= ~BOSTA_KAPALI_1;
        RCC->AHB2ENR &= ~RCC_AHB2ENR_ADC12EN;
        RCC->AHB1ENR &= ~(RCC_AHB1ENR_DMA1EN | RCC_AHB1ENR_DMAMUX1EN);
        MODIFY_REG(RCC->CFGR, RCC_CFGR_SW, RCC_CFGR_SW_HSE);
        while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSE)
            ;
        SysTick->LOAD = HSE_VALUE / 1000 - 1;
        SysTick->VAL = 0;
        CLEAR_BIT(RCC->CR, RCC_CR_PLLON | RCC_CR_HSION);
        HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE2);  // 26 MHz'e kadar yeter
    } else {
        HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);
        SET_BIT(RCC->CR, RCC_CR_PLLON);
        while (!(RCC->CR & RCC_CR_PLLRDY))
            ;
        // 170 MHz'e iki adımda çık (saat_kur'daki gibi)
        MODIFY_REG(RCC->CFGR, RCC_CFGR_HPRE | RCC_CFGR_SW, RCC_CFGR_HPRE_DIV2 | RCC_CFGR_SW_PLL);
        while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL)
            ;
        for (volatile int i = 0; i < 100; i++)
            ;
        CLEAR_BIT(RCC->CFGR, RCC_CFGR_HPRE);
        SysTick->LOAD = (uint32_t)SAAT_HZ / 1000 - 1;
        SysTick->VAL = 0;
        RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN | RCC_AHB1ENR_DMAMUX1EN;
        RCC->AHB2ENR |= RCC_AHB2ENR_ADC12EN;
        RCC->APB1ENR1 |= BOSTA_KAPALI_1;
        (void)RCC->APB1ENR1;  // saat gerçekten gelsin
        TIM3->CR1 |= TIM_CR1_CEN;
    }
    __enable_irq();
}

void buzzer(int hz) {
    if (hz <= 0) {
        TIM2->CCR3 = 0;
        return;
    }
    uint32_t a = 1000000u / hz;
    TIM2->ARR = a - 1;
    TIM2->CCR3 = a / 2;
}

void led(bool y) { yaz(GPIOB, GPIO_PIN_11, y); }

bool sw_arama(void) { return (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_10) == GPIO_PIN_RESET) != ANAHTAR_TERS; }

bool tus(void) { return HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15) == GPIO_PIN_RESET; }

void kod_yaz(int x, int y, int z) {
    static const uint32_t bx[5] = {GPIO_PIN_5, GPIO_PIN_6, GPIO_PIN_7, GPIO_PIN_8, GPIO_PIN_9};
    for (int i = 0; i < 5; i++)
        yaz(GPIOB, bx[i], x >> i & 1);
    yaz(GPIOC, GPIO_PIN_13, y & 1);
    yaz(GPIOC, GPIO_PIN_14, y >> 1 & 1);
    yaz(GPIOC, GPIO_PIN_15, y >> 2 & 1);
    yaz(GPIOB, GPIO_PIN_4, y >> 3 & 1);
    yaz(GPIOB, GPIO_PIN_3, y >> 4 & 1);
    static const uint32_t bz[4] = {GPIO_PIN_12, GPIO_PIN_13, GPIO_PIN_14, GPIO_PIN_15};
    for (int i = 0; i < 4; i++)
        yaz(GPIOB, bz[i], z >> i & 1);
}

// ------------------------------------------------------------------ ADC + DMA
static void adc_kur(ADC_HandleTypeDef *a, ADC_TypeDef *hw, DMA_HandleTypeDef *d, DMA_Channel_TypeDef *ch,
                    uint32_t istek) {
    d->Instance = ch;
    d->Init.Request = istek;
    d->Init.Direction = DMA_PERIPH_TO_MEMORY;
    d->Init.PeriphInc = DMA_PINC_DISABLE;
    d->Init.MemInc = DMA_MINC_ENABLE;
    d->Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    d->Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    d->Init.Mode = DMA_CIRCULAR;
    d->Init.Priority = DMA_PRIORITY_VERY_HIGH;
    HAL_DMA_Init(d);
    __HAL_LINKDMA(a, DMA_Handle, *d);
    a->Instance = hw;
    a->Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    a->Init.Resolution = ADC_RESOLUTION_12B;
    a->Init.DataAlign = ADC_DATAALIGN_RIGHT;
    a->Init.ScanConvMode = ADC_SCAN_ENABLE;
    a->Init.EOCSelection = ADC_EOC_SEQ_CONV;
    a->Init.NbrOfConversion = 3;
    a->Init.ContinuousConvMode = DISABLE;
    a->Init.ExternalTrigConv = ADC_EXTERNALTRIG_T6_TRGO;
    a->Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
    a->Init.DMAContinuousRequests = ENABLE;
    a->Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
    a->Init.OversamplingMode = DISABLE;
    HAL_ADC_Init(a);
    HAL_ADCEx_Calibration_Start(a, ADC_SINGLE_ENDED);
}

static void kanal(ADC_HandleTypeDef *a, uint32_t k, uint32_t sira) {
    ADC_ChannelConfTypeDef c = {0};
    c.Channel = k;
    c.Rank = sira;
    c.SamplingTime = ADC_SAMPLETIME_12CYCLES_5;
    c.SingleDiff = ADC_SINGLE_ENDED;
    c.OffsetNumber = ADC_OFFSET_NONE;
    HAL_ADC_ConfigChannel(a, &c);
}

void adc_durdur(void) {
    TIM6->CR1 = 0;
    HAL_ADC_Stop_DMA(&a1);
    HAL_ADC_Stop_DMA(&a2);
}

void adc_baslat(adc_mod_t m) {
    adc_durdur();
    mod = m;
    if (m == ADC_ARAMA) {
        kanal(&a1, ADC_CHANNEL_1, ADC_REGULAR_RANK_1);
        kanal(&a1, ADC_CHANNEL_2, ADC_REGULAR_RANK_2);
        kanal(&a1, ADC_CHANNEL_3, ADC_REGULAR_RANK_3);
    } else {
        kanal(&a1, ADC_CHANNEL_4, ADC_REGULAR_RANK_1);
        kanal(&a1, ADC_CHANNEL_4, ADC_REGULAR_RANK_2);
        kanal(&a1, ADC_CHANNEL_4, ADC_REGULAR_RANK_3);
    }
    kanal(&a2, ADC_CHANNEL_17, ADC_REGULAR_RANK_1);
    kanal(&a2, ADC_CHANNEL_13, ADC_REGULAR_RANK_2);
    kanal(&a2, ADC_CHANNEL_3, ADC_REGULAR_RANK_3);
    dsp_devam();
    top_n = 0;
    HAL_ADC_Start_DMA(&a1, (uint32_t *)b1, 2 * YARI);
    HAL_ADC_Start_DMA(&a2, (uint32_t *)b2, 2 * YARI);
    __HAL_DMA_DISABLE_IT(&d1, DMA_IT_HT | DMA_IT_TC | DMA_IT_TE);  // iki ADC aynı anda bitiyor, tek kesme yeter
    TIM6->CNT = 0;
    TIM6->CR1 = TIM_CR1_CEN;
}

// Her 1 ms'de bir: yeni yarıyı I/Q'ya çevir
static void paket(int yari) {
    int32_t hi[3][2], lo[3][2];
    int s = dsp_iq(b1 + yari * YARI, hi);
    dsp_iq(b2 + yari * YARI, lo);
    if (top_n > 0) {
        for (int e = 0; e < 3; e++)
            top_lo[e] += dsp_genlik(lo[e]) / KAZANC_LO;
        top_mon += dsp_genlik(hi[0]);
        top_n--;
    }
    if (mod == ADC_ARAMA && dsp_ekle(hi, lo, s > 1750))
        SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;  // ağır hesabı düşük öncelikli PendSV'ye bırak
}

void DMA1_Channel2_IRQHandler(void) {
    uint32_t f = DMA1->ISR;
    if (f & DMA_ISR_HTIF2) {
        DMA1->IFCR = DMA_IFCR_CHTIF2;
        paket(0);
    }
    if (f & DMA_ISR_TCIF2) {
        DMA1->IFCR = DMA_IFCR_CTCIF2;
        paket(1);
    }
    if (f & DMA_ISR_TEIF2)
        DMA1->IFCR = DMA_IFCR_CTEIF2;
}

void PendSV_Handler(void) { dsp_pencere(); }

// Liste her an PendSV tarafından değişebilir; kopyalarken kesmeleri kısa süre kapat
int vericiler(verici_t l[EN_COK_VERICI]) {
    __disable_irq();
    int n = dsp_vericiler(l);
    __enable_irq();
    return n;
}

void isaretle(int no, bool i) {
    __disable_irq();
    dsp_isaretle(no, i);
    __enable_irq();
}

void listeyi_unut(void) {
    __disable_irq();
    dsp_sifirla();
    __enable_irq();
}

void adc_ortala(int n, float lo[3], float *mon) {
    top_n = 0;
    for (int e = 0; e < 3; e++)
        top_lo[e] = 0;
    top_mon = 0;
    __DSB();
    top_n = n;
    uint32_t t = ms();
    while (top_n > 0 && ms() - t < (uint32_t)n + 20)
        __WFI();
    for (int e = 0; e < 3; e++)
        lo[e] = top_lo[e] / n;
    if (mon)
        *mon = top_mon / n;
}

// Pil: ADC'yi kısa süre durdurup PA7'yi okur. Kartta 100k/100k bölücü var, o yüzden 2 ile çarpıyoruz.
float pil_volt(void) {
    bool calisiyor = TIM6->CR1 & TIM_CR1_CEN;
    adc_mod_t eski = mod;
    adc_durdur();
    ADC_ChannelConfTypeDef c = {0};
    c.Channel = ADC_CHANNEL_4;
    c.Rank = ADC_REGULAR_RANK_1;
    c.SamplingTime = ADC_SAMPLETIME_640CYCLES_5;
    c.SingleDiff = ADC_SINGLE_ENDED;
    c.OffsetNumber = ADC_OFFSET_NONE;
    a2.Init.NbrOfConversion = 1;
    a2.Init.ScanConvMode = ADC_SCAN_DISABLE;
    a2.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    a2.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    a2.Init.DMAContinuousRequests = DISABLE;
    HAL_ADC_Init(&a2);
    HAL_ADC_ConfigChannel(&a2, &c);
    uint32_t t = 0;
    for (int i = 0; i < 16; i++) {
        HAL_ADC_Start(&a2);
        HAL_ADC_PollForConversion(&a2, 5);
        t += HAL_ADC_GetValue(&a2);
    }
    HAL_ADC_Stop(&a2);
    a2.Init.NbrOfConversion = 3;
    a2.Init.ScanConvMode = ADC_SCAN_ENABLE;
    a2.Init.ExternalTrigConv = ADC_EXTERNALTRIG_T6_TRGO;
    a2.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
    a2.Init.DMAContinuousRequests = ENABLE;
    HAL_ADC_Init(&a2);
    if (calisiyor)
        adc_baslat(eski);
    return t / 16.0f * ADC_VOLT * 2.0f;
}

// ------------------------------------------------------------------ I2C: ekran ve hareket sensörü
static void i2c_kur(void) {
    __HAL_RCC_I2C2_CLK_ENABLE();
    bacak(GPIOA, GPIO_PIN_8 | GPIO_PIN_9, GPIO_MODE_AF_OD, GPIO_PULLUP, GPIO_AF4_I2C2);
    i2.Instance = I2C2;
    i2.Init.Timing = 0x30B12240;  // 170 MHz'ten ≈ 400 kHz
    i2.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    HAL_I2C_Init(&i2);
}

bool i2c_yaz(uint8_t adr, const uint8_t *v, int n) {
    return HAL_I2C_Master_Transmit(&i2, adr << 1, (uint8_t *)v, n, 50) == HAL_OK;
}

bool i2c_oku(uint8_t adr, uint8_t reg, uint8_t *v, int n) {
    return HAL_I2C_Mem_Read(&i2, adr << 1, reg, I2C_MEMADD_SIZE_8BIT, v, n, 20) == HAL_OK;
}

// LSM6DS3TR-C: 3 eksen ivme + 3 eksen dönüş hızı.  Adres 0x6A (SA0 bacağı toprakta)
#define IMU 0x6A

static bool imu_reg(uint8_t r, uint8_t v) {
    const uint8_t b[2] = {r, v};
    return i2c_yaz(IMU, b, 2);
}

bool imu_baslat(void) {
    uint8_t kim = 0;
    if (!i2c_oku(IMU, 0x0F, &kim, 1) || (kim != 0x6A && kim != 0x69 && kim != 0x6C))
        return false;  // 0x6A: DS3TR-C (diğerleri aynı ailenin uyumlu üyeleri)
    return imu_reg(0x12, 0x44) && imu_reg(0x15, 0x10) && imu_reg(0x16, 0x80) && imu_reg(0x10, 0x40) &&
           imu_reg(0x11, 0x00);
    //      BDU + adres otomatik artsın   ivme ve gyro düşük güçte        ivme 104 Hz ±2 g      gyro kapalı
}

void imu_gyro(bool ac) { imu_reg(0x11, ac ? 0x44 : 0x00); }  // 104 Hz, ±500 °/s  (sadece ARAMA'da açık, pil için)

bool imu_oku(imu_t *o) {
    int16_t h[6];
    if (!i2c_oku(IMU, 0x22, (uint8_t *)h, 12))
        return false;  // önce 3 gyro, sonra 3 ivme
    for (int i = 0; i < 3; i++) {
        o->w[i] = h[i] * 0.0175f;
        o->a[i] = h[i + 3] * 0.000061f;
    }
    return true;
}

// ------------------------------------------------------------------ Ayarları (kalibrasyon + cihaz numarası) kalıcı hafızada sakla (son 2 KB'lık sayfa)
#define SAYFA     63
#define SAKLA_ADR (FLASH_BASE + SAYFA * 2048u)
#define IMZA      0x43494732u

typedef struct {
    uint32_t imza;
    ayar_t k;
    uint32_t toplam;
} __attribute__((aligned(8))) kayit_t;

static uint32_t topla(const kayit_t *r) {
    const uint32_t *p = (const uint32_t *)&r->k;
    uint32_t s = IMZA;
    for (unsigned i = 0; i < sizeof(ayar_t) / 4; i++)
        s = s * 31 + p[i];
    return s;
}

bool ayar_oku(ayar_t *k) {
    const kayit_t *r = (const kayit_t *)SAKLA_ADR;
    if (r->imza != IMZA || r->toplam != topla(r))
        return false;
    *k = r->k;
    return true;
}

bool ayar_yaz(const ayar_t *k) {
    kayit_t r;
    memset(&r, 0, sizeof r);
    r.imza = IMZA;
    r.k = *k;
    r.toplam = topla(&r);
    FLASH_EraseInitTypeDef e = {0};
    uint32_t hata;
    e.TypeErase = FLASH_TYPEERASE_PAGES;
    e.Banks = FLASH_BANK_1;
    e.Page = SAYFA;
    e.NbPages = 1;
    HAL_FLASH_Unlock();
    bool ok = HAL_FLASHEx_Erase(&e, &hata) == HAL_OK;
    for (unsigned i = 0; ok && i < sizeof r; i += 8) {
        uint64_t v;
        memcpy(&v, (uint8_t *)&r + i, 8);
        ok = HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, SAKLA_ADR + i, v) == HAL_OK;
    }
    HAL_FLASH_Lock();
    ayar_t t;
    return ok && ayar_oku(&t);
}

uint32_t cip_no(void) { return HAL_GetUIDw0() ^ (HAL_GetUIDw1() * 2654435761u) ^ HAL_GetUIDw2(); }

// ------------------------------------------------------------------ USB'den yükleme modu (ST'nin çipe gömdüğü program)
void dfu_atla(void) {
    adc_durdur();
    HAL_RCC_DeInit();
    HAL_DeInit();
    SysTick->CTRL = 0;
    __disable_irq();
    for (int i = 0; i < 4; i++) {
        NVIC->ICER[i] = 0xFFFFFFFF;
        NVIC->ICPR[i] = 0xFFFFFFFF;
    }
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    __HAL_SYSCFG_REMAPMEMORY_SYSTEMFLASH();
    __enable_irq();
    const uint32_t *t = (const uint32_t *)0x1FFF0000;
    void (*git)(void) = (void (*)(void))t[1];
    __set_MSP(t[0]);
    git();
    for (;;)
        ;
}

bool hw_baslat(void) {
    HAL_Init();
    bool k = saat_kur();
    gpio_kur();
    timer_kur();
    i2c_kur();
    __HAL_RCC_DMAMUX1_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();
    __HAL_RCC_ADC12_CLK_ENABLE();
    adc_kur(&a1, ADC1, &d1, DMA1_Channel1, DMA_REQUEST_ADC1);
    adc_kur(&a2, ADC2, &d2, DMA1_Channel2, DMA_REQUEST_ADC2);
    d3.Instance = DMA1_Channel3;
    d3.Init.Request = DMA_REQUEST_TIM3_UP;
    d3.Init.Direction = DMA_MEMORY_TO_PERIPH;
    d3.Init.PeriphInc = DMA_PINC_DISABLE;
    d3.Init.MemInc = DMA_MINC_ENABLE;
    d3.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    d3.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    d3.Init.Mode = DMA_CIRCULAR;
    d3.Init.Priority = DMA_PRIORITY_HIGH;
    HAL_DMA_Init(&d3);  // tx_frekans için
    HAL_NVIC_SetPriority(DMA1_Channel2_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(DMA1_Channel2_IRQn);
    HAL_NVIC_SetPriority(PendSV_IRQn, 14, 0);
    HAL_NVIC_SetPriority(SysTick_IRQn, 0, 0);
    dsp_hazirla();
    return k;
}
