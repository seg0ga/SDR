#include "rx.h"
#include "modulate.h"
#include "demodulate.h"
#include "sdr.h"
#include "config.h"
#include "gui.h"

#include <SoapySDR/Formats.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int run_rx(const char *uri, SignalData &data) {
    SoapySDRDevice *sdr = make_device(uri);

    int sample_rate = 1e6;
    data.sample_rate = sample_rate;
    int rx_freq = freq1;
    int tx_freq = freq2;
    data.center_freq = rx_freq;
    const char *filename = "rxdata.pcm";

    SoapySDRDevice_setSampleRate(sdr, SOAPY_SDR_RX, 0, sample_rate);
    SoapySDRDevice_setSampleRate(sdr, SOAPY_SDR_TX, 0, sample_rate);
    SoapySDRDevice_setFrequency(sdr, SOAPY_SDR_RX, 0, rx_freq, NULL);
    SoapySDRDevice_setFrequency(sdr, SOAPY_SDR_TX, 0, tx_freq, NULL);

    size_t channels[] = {0};
    SoapySDRDevice_setGain(sdr, SOAPY_SDR_RX, *channels, 45.0);
    SoapySDRDevice_setGain(sdr, SOAPY_SDR_TX, *channels, 45.0);
    size_t channel_count = sizeof(channels) / sizeof(channels[0]);

    SoapySDRStream *rxStream = SoapySDRDevice_setupStream(sdr, SOAPY_SDR_RX, SOAPY_SDR_CS16, channels, channel_count, NULL);
    SoapySDRStream *txStream = SoapySDRDevice_setupStream(sdr, SOAPY_SDR_TX, SOAPY_SDR_CS16, channels, channel_count, NULL);

    SoapySDRDevice_activateStream(sdr, rxStream, 0, 0, 0);
    SoapySDRDevice_activateStream(sdr, txStream, 0, 0, 0);

    size_t rx_mtu = SoapySDRDevice_getStreamMTU(sdr, rxStream);
    size_t tx_mtu = SoapySDRDevice_getStreamMTU(sdr, txStream);
    data.samples.resize(rx_mtu);

    int16_t *rx_buffer = (int16_t*)malloc(2 * rx_mtu * sizeof(int16_t));
    int16_t *tx_buff = (int16_t*)calloc(2 * tx_mtu, sizeof(int16_t));

    size_t total_samples = tx_mtu;
    size_t num_symbols = total_samples / SPS;
    size_t num_bits = (mode ? num_symbols * 2 : num_symbols);

    int *rx_bits = (int*)malloc(rx_mtu * 2 * sizeof(int));
    int16_t *rx_filtered = (int16_t*)malloc(2 * rx_mtu * sizeof(int16_t));
    int16_t *rx_symbols = (int16_t*)malloc(2 * rx_mtu * sizeof(int16_t));
    int *tx_bits = (int*)malloc(num_bits * sizeof(int));
    int16_t *mod_sym = (int16_t*)malloc(2 * num_symbols * sizeof(int16_t));
    int16_t *upsampled = (int16_t*)malloc(2 * total_samples * sizeof(int16_t));
    int16_t *final = (int16_t*)malloc(2 * total_samples * sizeof(int16_t));

    const long timeoutUs = 400000;
    long long last_time = 0;
    FILE *file = fopen(filename, "w");
    size_t buffers_read = 0;

    for (size_t i = 2; i < 2 * tx_mtu; i += 2) {
        tx_buff[i] = 1500 << 4;
        tx_buff[i + 1] = 1500 << 4;
    }

    void *rx_buffs[] = {rx_buffer};
    while (data.running) {
        int flags;
        long long timeNs = last_time;
        int sr = SoapySDRDevice_readStream(sdr, rxStream, rx_buffs, rx_mtu, &flags, &timeNs, timeoutUs);

        if (sr > 0){
            for (int i = 0; i < sr; i++){
                data.samples[i]=std::complex<double>(rx_buffer[2*i],rx_buffer[2*i+1]);}

            matched_filter(rx_buffer, rx_filtered, (size_t)sr);
            size_t sym_count = mueller_muller(rx_filtered, (size_t)sr, rx_symbols, SPS);
            double freq_offset=0.0;
            freq_sync(rx_symbols, sym_count, &freq_offset);
            demodulate_bits(rx_symbols, rx_bits, sym_count, mode);

            if (buffers_read%10==0){
                size_t bit_count=mode?sym_count*2:sym_count;
                printf("RX bits (%zu): ", bit_count);
                for (size_t i = 0; i < bit_count; i++) {
                    printf("%d", rx_bits[i]);}
                printf("\n");}}

        printf("Buffer: %lu - Samples: %i, Flags: %i, Time: %lli, TimeDiff: %lli\n", buffers_read, sr, flags, timeNs, timeNs - last_time);
        last_time = timeNs;

        long long tx_time = last_time + (4 * 1000 * 1000);

        fwrite(rx_buffer, 2 * (size_t)sr * sizeof(int16_t), 1, file);
        buffers_read++;
    }

    fclose(file);
    free(rx_buffer);
    free(rx_bits);
    free(rx_filtered);
    free(rx_symbols);
    free(tx_buff);
    free(tx_bits);
    free(mod_sym);
    free(upsampled);
    free(final);
    SoapySDRDevice_deactivateStream(sdr, rxStream, 0, 0);
    SoapySDRDevice_deactivateStream(sdr, txStream, 0, 0);
    SoapySDRDevice_closeStream(sdr, rxStream);
    SoapySDRDevice_closeStream(sdr, txStream);
    SoapySDRDevice_unmake(sdr);
}
