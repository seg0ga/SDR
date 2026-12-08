#ifndef DEMODULATE_H
#define DEMODULATE_H

#include <stdint.h>
#include <stddef.h>

void matched_filter(const int16_t *in, int16_t *out, size_t num);
int barker(const int *rx_bits, size_t num_bits);
size_t freq_sync(int16_t *in, size_t num, double *freq_offset);
size_t mueller_muller(const int16_t *in, size_t num, int16_t *out, int sps);
void demodulate_bits(const int16_t *sym, int *bits, size_t num_symbols, int mod_mode);

#endif

