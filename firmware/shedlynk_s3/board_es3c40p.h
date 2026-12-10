// ============================================================================
//  BOARD: LCDwiki ES3C40P  (ESP32-S3, 4.0" 480x320 IPS, ST7796S SPI, FT6336 touch)
//  Pin numbers from LCDwiki's own pin table. Change them HERE only.
// ============================================================================
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

// ---- on the board ----
#define PIN_LCD_CS    10
#define PIN_LCD_DC    46
#define PIN_LCD_SCK   12
#define PIN_LCD_MOSI  11
#define PIN_LCD_MISO  13
#define PIN_LCD_BL    45      // HIGH = on.  LCD reset is tied to the board's reset button.
#define PIN_TP_SDA    16
#define PIN_TP_SCL    15
#define PIN_TP_RST    18
#define PIN_TP_INT    17
#define PIN_RGB_LED   42      // one addressable RGB LED on the back of the board
#define PIN_AMP_EN     1      // speaker amp, LOW = on. Held HIGH (off) in this sketch.
#define PIN_SD_CLK    38
#define PIN_SD_CMD    40
#define PIN_SD_D0     39
#define PIN_SD_D1     41
#define PIN_SD_D2     48
#define PIN_SD_D3     47

// ---- what we wire (see WIRING_S3.md) ----
#define PIN_NANO_RX   44      // UART plug RXD  <- divider tap <- Nano TX1
#define PIN_NANO_TX   14      // v1.3.2: IO header IO14 -> Nano RX0 (UART plug TXD/IO43 no longer used)
#define PIN_DHT       21      // IO header: DHT22 data
#define PIN_VBAT       2      // IO header: voltage module S pin (ADC1)
// IO3 and IO14 on the IO header are spare.

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ST7796 _panel;
    lgfx::Bus_SPI      _bus;
    lgfx::Light_PWM    _light;
    lgfx::Touch_FT5x06 _touch;      // FT6336 speaks the same protocol
public:
    LGFX(bool invert, bool swapRB, uint8_t touchRot) {
        {
            auto c = _bus.config();
            c.spi_host    = SPI2_HOST;
            c.spi_mode    = 0;
            c.freq_write  = 40000000;
            c.freq_read   = 16000000;
            c.spi_3wire   = false;
            c.use_lock    = true;
            c.dma_channel = SPI_DMA_CH_AUTO;
            c.pin_sclk    = PIN_LCD_SCK;
            c.pin_mosi    = PIN_LCD_MOSI;
            c.pin_miso    = PIN_LCD_MISO;
            c.pin_dc      = PIN_LCD_DC;
            _bus.config(c);
            _panel.setBus(&_bus);
        }
        {
            auto c = _panel.config();
            c.pin_cs       = PIN_LCD_CS;
            c.pin_rst      = -1;
            c.pin_busy     = -1;
            c.panel_width  = 320;
            c.panel_height = 480;
            c.readable     = true;
            c.invert       = invert;
            c.rgb_order    = swapRB;
            c.dlen_16bit   = false;
            c.bus_shared   = false;
            _panel.config(c);
        }
        {
            auto c = _light.config();
            c.pin_bl      = PIN_LCD_BL;
            c.invert      = false;
            c.freq        = 12000;
            c.pwm_channel = 7;
            _light.config(c);
            _panel.setLight(&_light);
        }
        {
            auto c = _touch.config();
            c.x_min = 0; c.x_max = 319;
            c.y_min = 0; c.y_max = 479;
            c.pin_int    = -1;               // polled; INT (IO17) isn't needed
            c.bus_shared = false;
            c.offset_rotation = touchRot;
            c.i2c_port = 0;
            c.i2c_addr = 0x38;
            c.pin_sda  = PIN_TP_SDA;
            c.pin_scl  = PIN_TP_SCL;
            c.freq     = 400000;
            _touch.config(c);
            _panel.setTouch(&_touch);
        }
        setPanel(&_panel);
    }
    bool touchChipFound() { return _touch.init(); }
};
