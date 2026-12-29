#include <driver/i2c_master.h>
#include <driver/spi_common.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>

#include <memory>

#include "application.h"
#include "backlight.h"
#include "button.h"
#include "cat_clock.h"
#include "cat_controller.h"
#include "cat_display.h"
#include "cat_http.h"
#include "cat_pairing.h"
#include "cat_reminders.h"
#include "cat_storage.h"
#include "cat_tools.h"
#include "codecs/no_audio_codec.h"
#if CONFIG_LUCKY_CAT_WOKWI
#include <esp_lcd_ili9341.h>
#include <ssid_manager.h>

#include "codecs/dummy_audio_codec.h"
#endif
#include "config.h"
#include "led/led.h"
#include "wifi_board.h"
#include "wifi_manager.h"

class LuckyCatBoard : public WifiBoard {
private:
    Button boot_button_;
    Button touch_button_;
    i2c_master_bus_handle_t sensor_bus_ = nullptr;
    CatDisplay* display_ = nullptr;
    CatPairing pairing_;
    CatReminders reminders_;
    std::unique_ptr<CatController> cat_;
    std::unique_ptr<CatHttp> http_;
    bool joining_new_wifi_ = false;

    void InitializeSensorBus() {
        i2c_master_bus_config_t config = {};
        config.i2c_port = SENSOR_I2C_PORT;
        config.sda_io_num = SENSOR_I2C_SDA_PIN;
        config.scl_io_num = SENSOR_I2C_SCL_PIN;
        config.clk_source = I2C_CLK_SRC_DEFAULT;
        config.glitch_ignore_cnt = 7;
        config.flags.enable_internal_pullup = 1;
        ESP_ERROR_CHECK(i2c_new_master_bus(&config, &sensor_bus_));
    }

    void InitializeDisplay() {
        spi_bus_config_t bus_config = {};
        bus_config.mosi_io_num = DISPLAY_MOSI_PIN;
        bus_config.miso_io_num = GPIO_NUM_NC;
        bus_config.sclk_io_num = DISPLAY_CLK_PIN;
        bus_config.quadwp_io_num = GPIO_NUM_NC;
        bus_config.quadhd_io_num = GPIO_NUM_NC;
        bus_config.max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
        ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus_config, SPI_DMA_CH_AUTO));

        esp_lcd_panel_io_handle_t panel_io = nullptr;
        esp_lcd_panel_io_spi_config_t io_config = {};
        io_config.cs_gpio_num = DISPLAY_CS_PIN;
        io_config.dc_gpio_num = DISPLAY_DC_PIN;
        io_config.spi_mode = 0;
        io_config.pclk_hz = 40 * 1000 * 1000;
        io_config.trans_queue_depth = 10;
        io_config.lcd_cmd_bits = 8;
        io_config.lcd_param_bits = 8;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(SPI3_HOST, &io_config, &panel_io));

        esp_lcd_panel_handle_t panel = nullptr;
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = DISPLAY_RST_PIN;
        panel_config.bits_per_pixel = 16;
#if CONFIG_LUCKY_CAT_WOKWI
        panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR;
        ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(panel_io, &panel_config, &panel));
#else
        panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
        ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(panel_io, &panel_config, &panel));
#endif
        esp_lcd_panel_reset(panel);
        esp_lcd_panel_init(panel);
        esp_lcd_panel_invert_color(panel, DISPLAY_INVERT_COLOR);
        esp_lcd_panel_swap_xy(panel, DISPLAY_SWAP_XY);
        esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y);

        display_ = new CatDisplay(panel_io, panel, DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_OFFSET_X,
                                  DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y,
                                  DISPLAY_SWAP_XY);
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            if (Application::GetInstance().GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
            } else if (WifiManager::GetInstance().IsConnected()) {
                pairing_.ShowNewCode();
            }
        });
        boot_button_.OnLongPress([]() { cat_storage::FactoryReset(); });
        touch_button_.OnClick([this]() { cat_->Send(CatEvent::kTap); });
        touch_button_.OnDoubleClick([this]() { cat_->Send(CatEvent::kDoubleTap); });
        touch_button_.OnLongPress([this]() { cat_->Send(CatEvent::kHold); });
    }

    void OnWifiEvent(NetworkEvent event) {
        switch (event) {
            case NetworkEvent::Connected:
                http_->Start();
                if (joining_new_wifi_) {
                    joining_new_wifi_ = false;
                    display_->ClearChatMessages();  // the setup instructions
                    cat_->Send(CatEvent::kGoodNews);
                }
                break;
            case NetworkEvent::WifiConfigModeEnter:
                // The setup hotspot is open to anyone nearby.
                http_->Stop();
                joining_new_wifi_ = true;
                break;
            default:
                break;
        }
    }

public:
    LuckyCatBoard()
        : boot_button_(BOOT_BUTTON_GPIO, /*active_high=*/false, /*long_press_time=*/10000),
          touch_button_(TOUCH_BUTTON_GPIO, /*active_high=*/true, /*long_press_time=*/2000) {
        InitializeSensorBus();
        InitializeDisplay();
        cat_ = std::make_unique<CatController>(display_, pairing_, reminders_, sensor_bus_);
        http_ = std::make_unique<CatHttp>(*cat_, *display_, pairing_, reminders_);
        InitializeButtons();
        RegisterCatTools(*cat_, *display_, reminders_);
        GetBacklight()->RestoreBrightness();
    }

    // Called once the display and the audio service are running.
    void StartNetwork() override {
        cat_->ApplyProfile(cat_storage::LoadProfile());
        reminders_.Load();  // after the timezone
        cat_->Start();
#if CONFIG_LUCKY_CAT_WOKWI
        if (SsidManager::GetInstance().GetSsidList().empty()) {
            SsidManager::GetInstance().AddSsid("Wokwi-GUEST", "");
        }
#endif
        WifiBoard::StartNetwork();
        cat_clock::StartSync();
    }

    void SetNetworkEventCallback(NetworkEventCallback callback) override {
        WifiBoard::SetNetworkEventCallback(
            [this, callback = std::move(callback)](NetworkEvent event, const std::string& data) {
                callback(event, data);
                Application::GetInstance().Schedule([this, event]() { OnWifiEvent(event); });
            });
    }

    // The light ring belongs to the cat, not to the assistant's status LED.
    Led* GetLed() override {
        static NoLed led;
        return &led;
    }

    AudioCodec* GetAudioCodec() override {
#if CONFIG_LUCKY_CAT_WOKWI
        // Wokwi has no I2S on the ESP32-S3, a real write would block forever.
        static DummyAudioCodec audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE);
#else
        static NoAudioCodecSimplex audio_codec(
            AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE, AUDIO_I2S_SPK_GPIO_BCLK,
            AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT, AUDIO_I2S_MIC_GPIO_SCK,
            AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
#endif
        return &audio_codec;
    }

    Display* GetDisplay() override { return display_; }

    Backlight* GetBacklight() override {
        static PwmBacklight backlight(DISPLAY_BACKLIGHT_PIN, DISPLAY_BACKLIGHT_OUTPUT_INVERT);
        return &backlight;
    }
};

DECLARE_BOARD(LuckyCatBoard);
