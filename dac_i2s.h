#ifndef DAC_INMP441_H
#define DAC_INMP441_H

#include "audio_codec.h"
#include <driver/gpio.h>
#include <driver/dac_oneshot.h>

class DacINMP441 : public AudioCodec {
public:
    DacINMP441(int input_sample_rate, 
               int output_sample_rate,
               gpio_num_t mic_sck,
               gpio_num_t mic_ws,
               gpio_num_t mic_din,
               dac_channel_t dac_channel = DAC_CHAN_0);
               
    virtual ~DacINMP441();    
private:
    
    dac_channel_t dac_channel_;
    i2s_chan_handle_t rx_handle_;
    virtual int Write(const int16_t* data, int samples) override;
    virtual int Read(int16_t* dest, int samples) override;
};
#endif // DAC_INMP441_H
