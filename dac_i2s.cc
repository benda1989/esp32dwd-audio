#include "dac_i2s.h"
#include <esp_log.h>
#include <cmath>
#include <driver/i2s.h>
#include <driver/dac.h>

#define TAG "DAC_INMP441"

DacINMP441::DacINMP441(int input_sample_rate,
                      int output_sample_rate,
                      gpio_num_t mic_sck,
                      gpio_num_t mic_ws,
                      gpio_num_t mic_din,
                      dac_channel_t dac_channel)
    : dac_channel_(dac_channel), rx_handle_(nullptr)  {
    
    // 初始化成员变量
    input_sample_rate_ = input_sample_rate;
    output_sample_rate_ = output_sample_rate;
    // ===== 1. 初始化DAC =====
    dac_output_enable(dac_channel_);
    dac_output_voltage(dac_channel_, 128);  // 初始值1.65V

    // ===== 2. 配置I2S麦克风 =====

    i2s_chan_config_t chan_cfg = {
                .id = (i2s_port_t)0, 
                .role = I2S_ROLE_MASTER,
                .dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM,
                .dma_frame_num = AUDIO_CODEC_DMA_FRAME_NUM,
                .auto_clear_after_cb = true,
                .auto_clear_before_cb = false,
                .intr_priority = 0,
            };
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, nullptr, &rx_handle_));
    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = (uint32_t)input_sample_rate_,
            .clk_src = I2S_CLK_SRC_DEFAULT,
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,
			#ifdef   I2S_HW_VERSION_2
				.ext_clk_freq_hz = 0,
			#endif
        },
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_32BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_MONO,
            .slot_mask = I2S_STD_SLOT_LEFT,
            .ws_width = I2S_DATA_BIT_WIDTH_32BIT,
            .ws_pol = false,
            .bit_shift = true,
            #ifdef   I2S_HW_VERSION_2
                .left_align = true,
                .big_endian = false,
                .bit_order_lsb = false
            #endif

        },
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = mic_sck,
            .ws = mic_ws,
            .dout = I2S_GPIO_UNUSED,
            .din = mic_din,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false
            }
        }
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle_, &std_cfg));
}


DacINMP441::~DacINMP441() {
    if (rx_handle_ != nullptr) {
        ESP_ERROR_CHECK(i2s_channel_disable(rx_handle_));
    }
    // 禁用DAC输出
    dac_output_disable(dac_channel_);
}

int DacINMP441::Write(const int16_t* data, int samples) {
    // dac_output_enable(dac_channel_);
    for (int i = 0; i < samples; i++) {
        // 音量控制（平方曲线更符合人耳感知）
        float vol = pow(output_volume_ / 100.0f, 2);
        int32_t sample = data[i] * vol;
        
        // 16位有符号转8位无符号
        uint8_t dac_val = static_cast<uint8_t>(
            std::max(0, std::min(255, static_cast<int>((sample >> 8) + 128)))
        );
        dac_output_voltage(dac_channel_, dac_val);
        esp_rom_delay_us(1000000 / output_sample_rate_);  // 精确延时
    }
    // dac_output_disable(dac_channel_);
    return samples;
}

int DacINMP441::Read(int16_t* dest, int samples) {
    size_t bytes_read;

    std::vector<int32_t> bit32_buffer(samples);
    if (i2s_channel_read(rx_handle_, bit32_buffer.data(), samples * sizeof(int32_t), &bytes_read, portMAX_DELAY) != ESP_OK) {
        ESP_LOGE(TAG, "Read Failed!");
        return 0;
    }

    samples = bytes_read / sizeof(int32_t);
    for (int i = 0; i < samples; i++) {
        int32_t value = bit32_buffer[i] >> 12;
        dest[i] = (value > INT16_MAX) ? INT16_MAX : (value < -INT16_MAX) ? -INT16_MAX : (int16_t)value;
    }
    return samples;
}
// void DacINMP441::SetOutputVolume(int volume) {
//     // 确保音量在0-100范围内
//     output_volume_ = std::max(0, std::min(100, volume));
// }
