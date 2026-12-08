#include "demodulate.h"
#include "config.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void matched_filter(const int16_t *in, int16_t *out, size_t num){
    for (size_t n=0; n < num; n++) {
        int32_t i=0;
        int32_t q=0;
        for (size_t k=0;k<SPS;k++){
            if (n>=k){
                size_t idx=n-k;
                i+=in[2*idx]*h[k];
                q+=in[2*idx+1]*h[k];}}
        out[2*n]=(int16_t)(i/SPS);
        out[2*n+1]=(int16_t)(q/SPS);}}


int barker(const int *rx_bits, size_t num_bits){
    if (num_bits<13) return -1;

    for (size_t i=0;i<=num_bits-13;i++){
        int corr = 0;
        for (size_t k = 0; k < 13; k++) {
            corr += (rx_bits[i + k] == barker_bits[k]) ? 1 : -1;}
        if (corr >= 12 || corr <= -12) {return (int)i;}}
    return -1;}

size_t freq_sync(int16_t *in, size_t num, double *freq_offset) {
    if (num==0) return 0;

    double phase=0.0;
    double omega=0.0;
    const double alpha=0.05;
    const double beta=0.001;

    for (size_t n=0;n<num;n++){
        double i=in[2*n];
        double q=in[2*n+1];
        double c=cos(phase);
        double s=sin(phase);
        double corrected_i=i*c-q*s;
        double corrected_q=i*s+q*c;

        in[2*n]=(int16_t)corrected_i;
        in[2*n+1]=(int16_t)corrected_q;

        double error;
        if (mode){error=((corrected_i>=0)?1.0:-1.0)*corrected_q-((corrected_q>=0)?1.0:-1.0)*corrected_i;} 
        else {error=((corrected_i>=0)?1.0:-1.0)*corrected_q;}

        double level=fabs(corrected_i)+ fabs(corrected_q)+ 1.0;
        error/=level;
        omega-=beta*error;
        phase+=omega-alpha*error;
        while (phase>3.141592653589793) phase-=6.283185307179586;
        while (phase<-3.141592653589793) phase+=6.283185307179586;}

    if (freq_offset) *freq_offset=omega;
    return num;}

size_t mueller_muller(const int16_t *in, size_t num, int16_t *out, int sps) {
    if (num<3 || sps<=0) return 0;

    double max_amp=1.0;
    for (size_t i=0;i<2*num;i++){
        double a=fabs((double)in[i]);
        if (a>max_amp) max_amp=a;}

    int16_t *out_rail=(int16_t*)calloc(2*(num+2),sizeof(int16_t));
    out[0]=out[1]=out[2]=out[3]=0;

    double mu=0.0;
    size_t i_in=0;
    size_t i_out=2;

    while (i_out<num && i_in<num){
        out[2*i_out]=in[2*i_in];
        out[2*i_out+1]=in[2*i_in+1];

        out_rail[2*i_out]=(out[2*i_out]>0)?1:-1;
        out_rail[2*i_out+1]=mode?((out[2*i_out+1]>0)?1:-1):0;

        double mm_val=(out[2*i_out]/max_amp)*out_rail[2*(i_out-1)]
                     -(out[2*(i_out-1)]/max_amp)*out_rail[2*i_out]
                     +(out[2*i_out+1]/max_amp)*out_rail[2*(i_out-1)+1]
                     -(out[2*(i_out-1)+1]/max_amp)*out_rail[2*i_out+1];

        mu+=sps+0.1*mm_val;
        int step=(int)floor(mu);
        if (step<1) step=1;
        i_in+=(size_t)step;
        mu=mu-floor(mu);
        i_out+=1;}

    free(out_rail);

    size_t count=i_out-2;
    memmove(out,out+4,2*count*sizeof(int16_t));
    return count;}

void demodulate_bits(const int16_t *sym, int *bits, size_t num_symbols, int mod_mode) {
    for (size_t i = 0; i < num_symbols; i++) {
        if (mod_mode) {
            bits[2*i]=(sym[2*i]>0)?1:0;
            bits[2*i+1]=(sym[2*i+1]>0)?1:0;} 
        else {
            bits[i]=(sym[2*i]>0)?1:0;}}}
