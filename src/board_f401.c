#include "board.h"
#include "board_config.h"
#include "buttons.h"
#include "rgb_led.h"

#define R32(a) (*(volatile uint32_t *)(a))
#define BIT(n) (1u << (n))
#define RCC 0x40023800u
#define SPI1 0x40013000u
#define SPI2 0x40003800u
#define TIM3 0x40000400u
#define I2C1 0x40005400u
#define DMA1 0x40026000u
#define S4 (DMA1 + 0x70u)
#define DMA2 0x40026400u
#define TFT_DMA_STREAM (DMA2 + 0x58u)
#define TFT_DMA_ERRORS (BIT(22)|BIT(24)|BIT(25))
#define TFT_DMA_FLAGS (TFT_DMA_ERRORS|BIT(26)|BIT(27))
#define SPI_DR(base) (*(volatile uint8_t *)((base) + 0x0cu))
#define I2C_SR1 R32(I2C1 + 0x14u)
#define I2C_SR2 R32(I2C1 + 0x18u)
static volatile uint32_t ticks;
static volatile unsigned audio_fault;
static volatile uint32_t audio_progress_ms;
volatile uint32_t audio_dma_stalls, audio_late;
/* Five missed half-buffer periods at 16 kHz. */
enum { AUDIO_STALL_MS=(5u*AUDIO_BLOCK_FRAMES*1000u+RG_SAMPLE_RATE-1u)/RG_SAMPLE_RATE };
volatile uint32_t audio_dma_errors, audio_dma_overruns;
static int16_t audio_buffer[4u * AUDIO_BLOCK_FRAMES] __attribute__((aligned(4)));

static uintptr_t gpio(char port) { return 0x40020000u + 0x400u * (unsigned)(port-'A'); }
static void pin_write(char port, unsigned pin, int high) {
    R32(gpio(port)+0x18u) = BIT(pin + (high ? 0u : 16u));
}
static void pin_config(char port, unsigned pin, unsigned mode, unsigned af, unsigned od, unsigned pull) {
    uintptr_t g = gpio(port);
    unsigned shift = pin * 2u;
    unsigned afshift = (pin % 8u) * 4u;
    uintptr_t afreg = g + 0x20u + (pin / 8u)*4u;
    R32(RCC+0x30u) |= BIT((unsigned)(port-'A'));
    (void)R32(RCC+0x30u);
    R32(afreg) = (R32(afreg) & ~(15u<<afshift)) | (af<<afshift);
    R32(g+4u) = (R32(g+4u) & ~BIT(pin)) | (od<<pin);
    R32(g+8u) = (R32(g+8u) & ~(3u<<shift)) | (2u<<shift);
    R32(g+12u) = (R32(g+12u) & ~(3u<<shift)) | (pull<<shift);
    R32(g) = (R32(g) & ~(3u<<shift)) | (mode<<shift);
}

typedef struct { char port; uint8_t pin; } Pin;
static const Pin keys[BUTTON_COUNT] = {{KEY_A_PORT,KEY_A_PIN},{KEY_B_PORT,KEY_B_PIN},
    {KEY_C_PORT,KEY_C_PIN},{KEY_D_PORT,KEY_D_PIN},{KEY_START_PORT,KEY_START_PIN},
    {KEY_USER_PORT,KEY_USER_PIN}};

void SysTick_Handler(void) { ++ticks; }
uint32_t board_ms(void) { return ticks; }
uint32_t board_subtick(void) { return R32(0xe000e018u); }
void board_delay(void *ctx, uint32_t ms) {
    (void)ctx;
    uint32_t start = ticks;
    while (ticks-start < ms) { __asm volatile ("wfi"); }
}
void board_idle(void) { __asm volatile ("wfi"); }

/* RM0368: TIM3_UP on DMA1 Stream 2 Channel 5.
   Audio uses Stream 4 Channel 0; TFT uses DMA2. */
#define RGB_DMA_STREAM (DMA1+0x40u)
#define RGB_DMA_ERRORS (BIT(16)|BIT(18)|BIT(19))
#define RGB_DMA_FLAGS (RGB_DMA_ERRORS|BIT(20)|BIT(21))
#define RGB_PERIOD (BOARD_CORE_MHZ*5u/4u)
#define RGB_ZERO_HIGH ((BOARD_CORE_MHZ*35u+50u)/100u)
#define RGB_ONE_HIGH ((BOARD_CORE_MHZ*65u+50u)/100u)
static uint16_t rgb_slots[RGB_LED_SLOTS] __attribute__((aligned(4)));
static unsigned rgb_active;
static RgbLed rgb_last[RGB_LED_COUNT];
static unsigned rgb_valid;
static uint32_t rgb_started;
static void beat_led_init(void) {
    R32(RCC+0x40u)|=BIT(1);
    R32(RCC+0x30u)|=BIT(21);
    (void)R32(RCC+0x40u);
    (void)R32(RCC+0x30u);
    R32(TIM3)=BIT(7);
    R32(TIM3+0x28u)=0;
    R32(TIM3+0x2cu)=RGB_PERIOD-1u;
    R32(TIM3+0x34u)=0;
    R32(TIM3+0x18u)=(6u<<4)|BIT(3);
    R32(TIM3+0x20u)=BIT(0);
    R32(TIM3+0x14u)=1u;
    pin_config(BEAT_LED_PORT,BEAT_LED_PIN,2,BEAT_LED_AF,0,0);
    R32(TIM3)|=BIT(0); /* idle continuously low */
}
static void rgb_stop(void) {
    R32(TIM3+0x0cu)=0; /* disable update DMA */
    R32(RGB_DMA_STREAM)&=~BIT(0);
    while (R32(RGB_DMA_STREAM)&BIT(0)) {}
    R32(DMA1+8u)=RGB_DMA_FLAGS;
    R32(TIM3+0x34u)=0;
    R32(TIM3+0x14u)=1u;
    rgb_active=0;
}
int board_rgb_led_submit(const RgbLed pixels[RGB_LED_COUNT]) {
    if (rgb_active) {
        uint32_t flags=R32(DMA1)&RGB_DMA_FLAGS;
        if (!(flags&(RGB_DMA_ERRORS|BIT(21))) && ticks-rgb_started<4u) return 0;
        rgb_stop();
        /* On error, leave the wire low until the following scheduled frame. */
        if (!(flags&BIT(21)) || (flags&RGB_DMA_ERRORS)) {
            rgb_valid=0;
            return 0;
        }
    }
    /* Only reuse completed DMA transfers. Refresh periodically after a strip reset. */
    if(rgb_valid && ticks-rgb_started<250u && rgb_led_same_output(pixels,rgb_last))return 1;
    for(unsigned i=0;i<RGB_LED_COUNT;i++)rgb_last[i]=pixels[i];
    rgb_valid=1;
    rgb_led_encode(rgb_slots,pixels,RGB_ZERO_HIGH,RGB_ONE_HIGH);
    R32(TIM3)&=~BIT(0);
    R32(TIM3+0x0cu)=0;
    R32(TIM3+0x34u)=0;
    R32(TIM3+0x14u)=1u; /* active CCR=0 and reset CNT */
    R32(TIM3+0x10u)=0;
    /* First bit goes in the preload register. Every following update
       latches the current bit and DMA writes the next bit. */
    R32(TIM3+0x34u)=rgb_slots[0];
    R32(DMA1+8u)=RGB_DMA_FLAGS;
    R32(RGB_DMA_STREAM+4u)=RGB_LED_SLOTS-1u;
    R32(RGB_DMA_STREAM+8u)=TIM3+0x34u;
    R32(RGB_DMA_STREAM+12u)=(uint32_t)(uintptr_t)&rgb_slots[1];
    R32(RGB_DMA_STREAM+0x14u)=0;
    __asm volatile ("dmb" ::: "memory");
    /* 16-bit memory/peripheral, memory increment, medium priority. */
    R32(RGB_DMA_STREAM)=(5u<<25)|BIT(16)|BIT(13)|BIT(11)|BIT(10)|BIT(6)|BIT(0);
    R32(TIM3+0x0cu)=BIT(8);
    rgb_started=ticks;
    rgb_active=1;
    R32(TIM3)|=BIT(0);
    return 1;
}
void board_beat_led_set(uint16_t duty) { (void)duty; }

void board_init(void) {
    /* HSI 16 MHz -> PLL input 1 MHz, PLLP /4, APB1 = CPU /2. */
    R32(RCC+0x40u) |= BIT(28);
    (void)R32(RCC+0x40u);
    R32(0x40007000u) |= 3u<<14;
    R32(0x40023c00u) = BIT(10)|BIT(9)|BIT(8)|2u;
    R32(RCC+0x04u) = 16u | ((BOARD_CORE_MHZ*4u)<<6) | (1u<<16) | (7u<<24);
    R32(RCC+0x08u) = 4u<<10;
    R32(RCC) |= BIT(24);
    while (!(R32(RCC) & BIT(25))) {}
    R32(RCC+0x08u) |= 2u;
    while ((R32(RCC+0x08u) & 12u) != 8u) {}
    R32(0xe000e014u) = BOARD_CORE_MHZ*1000u-1u;
    R32(0xe000e018u) = 0;
    R32(0xe000e010u) = 7;

    beat_led_init();
    for (unsigned i=0;i<BUTTON_COUNT;i++) pin_config(keys[i].port,keys[i].pin,0,0,0,1);
    pin_config(TFT_SPI_SCK_PORT,TFT_SPI_SCK_PIN,2,TFT_SPI_AF,0,0);
    pin_config(TFT_SPI_MOSI_PORT,TFT_SPI_MOSI_PIN,2,TFT_SPI_AF,0,0);
    pin_config(TFT_CS_PORT,TFT_CS_PIN,1,0,0,0);
    pin_config(TFT_DC_PORT,TFT_DC_PIN,1,0,0,0);
    pin_config(TFT_RESET_PORT,TFT_RESET_PIN,1,0,0,0);
    pin_write(TFT_CS_PORT,TFT_CS_PIN,1);
    pin_write(TFT_RESET_PORT,TFT_RESET_PIN,1);
    R32(RCC+0x44u) |= BIT(12);
    (void)R32(RCC+0x44u);
    R32(RCC+0x30u) |= BIT(22); /* DMA2 for SPI1 TX, independent of audio DMA1. */
    (void)R32(RCC+0x30u);
    /* SPI1 master, one-line transmit, software NSS. */
    R32(SPI1) = BIT(15)|BIT(14)|BIT(9)|BIT(8)|BIT(6)|(TFT_SPI_PRESCALER<<3)|BIT(2);

    pin_config(OLED_SCL_PORT,OLED_SCL_PIN,2,OLED_I2C_AF,1,1);
    pin_config(OLED_SDA_PORT,OLED_SDA_PIN,2,OLED_I2C_AF,1,1);
    R32(RCC+0x40u) |= BIT(21)|BIT(14);
    (void)R32(RCC+0x40u);
    /* I2C1 fast mode, up to 400 kHz, duty cycle 2. Round CCR up. */
    const unsigned apb1_mhz=BOARD_CORE_MHZ/2u;
    R32(I2C1+4u) = apb1_mhz;
    R32(I2C1+0x1cu) = BIT(15)|((apb1_mhz*10u+11u)/12u);
    R32(I2C1+0x20u) = (apb1_mhz*3u)/10u+1u;
    R32(I2C1) = BIT(0);
}

uint8_t board_buttons(void) {
    uint8_t mask = 0;
    for (unsigned i=0;i<BUTTON_COUNT;i++) {
        if (!(R32(gpio(keys[i].port)+0x10u) & BIT(keys[i].pin))) mask |= (uint8_t)BIT(i);
    }
    return mask;
}

/* Only the foreground submits TFT transactions. Audio stays on DMA1. */
static uint32_t tft_start;
static unsigned tft_pending;
volatile uint32_t tune_tft_dma_errors;
static void tft_release(void){
    while (!(R32(SPI1+8u)&BIT(1))) {}
    while (R32(SPI1+8u)&BIT(7)) {}
    pin_write(TFT_CS_PORT,TFT_CS_PIN,1);
}
int board_tft_finish(void *ctx){
    (void)ctx;
    if(!tft_pending)return 0;
    uint32_t status,start=tft_start;
    do {
        status=R32(DMA2)&TFT_DMA_FLAGS;
    } while (!(status&(TFT_DMA_ERRORS|BIT(27))) && ticks-start<50u);
    R32(SPI1+4u)&=~BIT(1);
    R32(TFT_DMA_STREAM)&=~BIT(0);
    while (R32(TFT_DMA_STREAM)&BIT(0)) {}
    R32(DMA2+8u)=TFT_DMA_FLAGS;
    tft_release();
    __asm volatile ("dmb" ::: "memory");
    tft_pending=0;
    if((status&BIT(27)) && !(status&TFT_DMA_ERRORS))return 0;
    ++tune_tft_dma_errors;
    return -1;
}

int board_tft_queue(void *ctx,const uint8_t *bytes,size_t count){
    if(board_tft_finish(ctx) || !count || count>16384u)return -1;
    pin_write(TFT_DC_PORT,TFT_DC_PIN,1);
    pin_write(TFT_CS_PORT,TFT_CS_PIN,0);
    tft_start=ticks;
    tft_pending=1;
    R32(DMA2+8u)=TFT_DMA_FLAGS;
    R32(TFT_DMA_STREAM+4u)=(uint32_t)count;
    R32(TFT_DMA_STREAM+8u)=SPI1+0x0cu;
    R32(TFT_DMA_STREAM+12u)=(uint32_t)(uintptr_t)bytes;
    /* Stream 3 channel 3, memory-to-peripheral, increment 8-bit memory. */
    __asm volatile ("dmb" ::: "memory");
    R32(TFT_DMA_STREAM)=(3u<<25)|BIT(10)|BIT(6)|BIT(0);
    R32(SPI1+4u)|=BIT(1);
    return 0;
}

int board_tft_write(void *ctx,int data,const uint8_t *bytes,size_t count){
    if(board_tft_finish(ctx))return -1;
    if(data && count>=128u && count<=16384u){
        if(board_tft_queue(ctx,bytes,count))return -1;
        return board_tft_finish(ctx);
    }
    pin_write(TFT_DC_PORT,TFT_DC_PIN,data);
    pin_write(TFT_CS_PORT,TFT_CS_PIN,0);
    for(size_t i=0;i<count;i++){
        while (!(R32(SPI1+8u)&BIT(1))) {}
        SPI_DR(SPI1)=bytes[i];
    }
    tft_release();
    return 0;
}
void board_tft_reset(void *ctx, int level) {
    (void)ctx;
    pin_write(TFT_RESET_PORT,TFT_RESET_PIN,level);
}


static int i2c_wait(uint32_t flag) {
    uint32_t start = ticks;
    for (;;) {
        uint32_t status = I2C_SR1;
        if (status & 0x0f00u) return -1;
        if (status & flag) return 0;
        if (ticks-start >= 3u) return -1;
    }
}
int board_oled_write(void *ctx, uint8_t addr, const uint8_t *bytes, size_t count) {
    (void)ctx;
    uint32_t start = ticks;
    while (I2C_SR2 & BIT(1)) if (ticks-start >= 3u) return -1;
    R32(I2C1) |= BIT(8);
    if (i2c_wait(BIT(0))) goto error;
    R32(I2C1+0x10u) = (uint32_t)addr<<1;
    if (i2c_wait(BIT(1))) goto error;
    (void)I2C_SR2;
    for (size_t i=0;i<count;i++) {
        if (i2c_wait(BIT(7))) goto error;
        R32(I2C1+0x10u) = bytes[i];
    }
    if (i2c_wait(BIT(2))) goto error;
    R32(I2C1) |= BIT(9);
    return 0;
error:
    R32(I2C1) |= BIT(9);
    I2C_SR1 = 0;
    return -1;
}

void board_audio_start(void) {
    pin_config(I2S_WS_PORT,I2S_WS_PIN,2,I2S_AF,0,0);
    pin_config(I2S_CK_PORT,I2S_CK_PIN,2,I2S_AF,0,0);
    pin_config(I2S_SD_PORT,I2S_SD_PIN,2,I2S_AF,0,0);
    /* 256 MHz PLLI2S VCO / 5 / 100 / 32 = 16 kHz LRCLK. */
    R32(RCC+0x84u) = (256u<<6)|(5u<<28);
    R32(RCC) |= BIT(26);
    while (!(R32(RCC)&BIT(27))) {}
    R32(SPI2+0x20u) = 50u;
    R32(SPI2+0x1cu) = BIT(11)|(2u<<8); /* Philips I2S master TX, 16-bit slots */
    R32(RCC+0x30u) |= BIT(21);
    (void)R32(RCC+0x30u);
    board_audio_resume();
}

void board_audio_suspend(void) {
    R32(SPI2+4u)&=~BIT(1);
    R32(SPI2+0x1cu)&=~BIT(10);
    R32(S4)&=~BIT(0);
    while (R32(S4)&BIT(0)) {}
    R32(DMA1+0x0cu)=0x3du;
    R32(0xe000e280u)=BIT(15); /* Clear pending IRQ after stopping the stream. */
}

void board_audio_resume(void) {
    for (unsigned i=0;i<4u*AUDIO_BLOCK_FRAMES;i++) audio_buffer[i]=0;
    audio_fault=0;
    audio_progress_ms=ticks;
    R32(DMA1+0x0cu)=0x3du;
    R32(S4+4u)=4u*AUDIO_BLOCK_FRAMES;
    R32(S4+8u)=SPI2+0x0cu;
    R32(S4+12u)=(uint32_t)(uintptr_t)audio_buffer;
    /* Stream4 Channel 0, memory -> peripheral, 16-bit circular, HT/TC/error IRQ. */
    R32(S4)=BIT(17)|BIT(16)|BIT(13)|BIT(11)|BIT(10)|BIT(8)|BIT(6)|BIT(4)|BIT(3)|BIT(2)|BIT(1);
    R32(0xe000e100u)=BIT(15);
    R32(S4)|=BIT(0);
    R32(SPI2+4u)|=BIT(1);
    R32(SPI2+0x1cu)|=BIT(10);
}

static int audio_stalled(void) {
    uint32_t last=audio_progress_ms;
    return ticks-last>=AUDIO_STALL_MS;
}

void board_audio_service(void) {
    if (!audio_fault && !audio_stalled()) return;
    __asm volatile ("cpsid i" ::: "memory");
    /* The IRQ may have completed between the initial check and masking. */
    if (audio_fault || audio_stalled()) {
        if (!audio_fault) ++audio_dma_stalls;
        board_audio_suspend();
        board_audio_resume();
    }
    __asm volatile ("cpsie i" ::: "memory");
}

void DMA1_Stream4_IRQHandler(void) {
    uint32_t flags=R32(DMA1+4u)&0x3du;
    R32(DMA1+0x0cu)=flags;
    if(flags&(BIT(4)|BIT(5))) audio_progress_ms=ticks;
    if (flags&(BIT(0)|BIT(2)|BIT(3))) {
        ++audio_dma_errors;
        audio_fault=1;
        R32(SPI2+4u)&=~BIT(1);
    } else if ((flags&(BIT(4)|BIT(5)))==(BIT(4)|BIT(5))) {
        ++audio_dma_overruns;
        /* Both events pending: fill only the half DMA is not reading. */
        unsigned remaining=R32(S4+4u);
        audio_fill(audio_buffer+(remaining>2u*AUDIO_BLOCK_FRAMES ? 2u*AUDIO_BLOCK_FRAMES : 0));
    } else if (flags&BIT(5)) audio_fill(audio_buffer+2u*AUDIO_BLOCK_FRAMES);
    else if (flags&BIT(4)) audio_fill(audio_buffer);
    /* A new boundary before we returned means the refill deadline was reached. */
    if((flags&0x30u) && (R32(DMA1+4u)&0x30u))++audio_late;
    __asm volatile ("dsb");
}
