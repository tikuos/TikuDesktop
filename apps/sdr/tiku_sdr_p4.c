/* TikuSDR
 * Authors: Ambuj Varshney <ambuj@tiku-os.org>
 * tiku_sdr_p4.c - P4/C6 spectra and contiguous I/Q over binary USB frames.
 * SPDX-License-Identifier: Apache-2.0
 */
#include "tiku_sdr.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <string.h>
#include <unistd.h>

int sdr_is_p4(const char *name)
{
    char text[48];unsigned n=0;
    for(;*name && n+1<sizeof text;name++)if(*name!='-' && *name!='_')text[n++]=(char)tolower((unsigned char)*name);
    text[n]=0;return !strcmp(text,"esp32p4");
}
/** @brief Read a little-endian packet field. */
static uint32_t p4_get(const uint8_t *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
/** @brief Write a little-endian packet field. */
static void p4_put(uint8_t *p,uint32_t v)
{for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(8*i));}
/** @brief Compute bytewise FNV-1a over a complete payload prefix. */
static uint32_t p4_hash(const uint8_t *p,unsigned n)
{uint32_t h=2166136261u;for(unsigned i=0;i<n;i++)h=(h^p[i])*16777619u;return h;}
/** @brief Write a bounded framed acknowledgement, failing a short write. */
static void p4_ack(sdr_t *st,uint32_t shot)
{
    uint8_t raw[20],wire[44];unsigned n=0,at=0;
    memcpy(raw,"SDRA",4);p4_put(raw+4,st->p4.session);p4_put(raw+8,st->p4.claim);p4_put(raw+12,shot);p4_put(raw+16,p4_hash(raw,16));
    wire[n++]=0xc0;wire[n++]=0xf8;
    for(unsigned i=0;i<20;i++){
        uint8_t b=raw[i];
        if(b==0xc0 || b==0xdb || !b){wire[n++]=0xdb;wire[n++]=b==0xc0?0xdc:b==0xdb?0xdd:0xde;}
        else wire[n++]=b;
    }
    wire[n++]=0xc0;
    for(unsigned tries=0;at<n && tries<50;tries++){
        ssize_t wrote=write(st->fd,wire+at,n-at);
        if(wrote>0)at+=(unsigned)wrote;
        else if(wrote<0 && errno!=EAGAIN && errno!=EINTR)break;
    }
    if(at!=n){st->p4.failed=1;snprintf(st->note,sizeof st->note,"P4 acknowledgement failed; receiver lease will expire.");}
}
void sdr_p4_open(sdr_t *st)
{
    st->p4.phase=5;st->p4.progress=st->now;st->state=SDR_STARTING;
    st->deadline=st->now+20000000;st->caps_known=0;st->tx.known=-2;st->tx.queued=0;
    sdr_link_command(st,"echo sdr caps");
}
void sdr_p4_line(sdr_t *st,const char *line)
{
    unsigned flags,lo,hi,rate,words,block,lease;int used=0;
    if(st->p4.phase==5 && sscanf(line,"SDR caps flags=%u MHz=%u:%u rate=%u words=%u block=%u lease=%us%n",
        &flags,&lo,&hi,&rate,&words,&block,&lease,&used)==7 && !line[used] &&
        (flags&36u)==36u && lo==2412 && hi==2462 && rate==80000000 && words==1024 && lease==30){
        st->p4.iq_rate=(flags&(1u<<19))?((flags&(1u<<20))?15625:3125):0;
        st->p4.continuous=(flags&16u)!=0;st->p4.ready=1;st->caps_known=1;
        st->caps_rates=st->model.caps_rates=1;st->caps_ffts=st->model.caps_ffts=7;
        st->caps_lo=st->caps_band_lo[0]=2412;st->caps_hi=st->caps_band_hi[0]=2462;st->caps_band_count=1;
        st->model.rate_override=st->p4.iq_rate?(st->p4.iq_rate==15625?7:8):1;st->model.fft_override=256;
        if(st->p4.iq_rate)st->caps_rates=st->model.caps_rates=1u<<(st->model.rate_override-1);
        sdr_model_range(&st->model,2425,2449);st->model.spectra=0;st->model.rejected=0;
    }
    if(st->p4.iq_rate && (st->p4.phase==2 || st->p4.phase==3)){
        unsigned mhz,rate,hz,session,claim,frames;used=0;
        if(sscanf(line,"SDRIQSTART mhz=%u rate=%u hz=%u session=%u claim=%u frames=%u%n",
            &mhz,&rate,&hz,&session,&claim,&frames,&used)==6 && !line[used] && mhz==(unsigned)st->p4.tune &&
            rate==(unsigned)st->p4.iq_rate && hz==128 && session && claim && frames==10000){
            st->p4.session=session;st->p4.claim=claim;st->p4.ready=1;st->p4.shot=0;st->p4.sample_offset=0;
            if(st->p4.phase==3)p4_ack(st,0);
        }
        int rc,stop;unsigned samples,dropped,missed,errors;used=0;
        if(sscanf(line,"SDRIQEXPORT rc=%d frames=%u samples=%u rate=%u dropped=%u missed=%u errors=%u stop=%d%n",
            &rc,&frames,&samples,&rate,&dropped,&missed,&errors,&stop,&used)==8 && !line[used]){
            st->stopped=stop==0;
            if(stop || (rc && !(rc==-6 && st->p4.phase==3)) || dropped || missed || errors ||
               rate!=(unsigned)st->p4.iq_rate || samples!=frames*1024u){
                st->p4.failed=1;snprintf(st->note,sizeof st->note,"P4 I/Q stream failed: status %d, dropped %u, missed %u, errors %u.",rc,dropped,missed,errors);
            }
        }
    }
    if(st->p4.phase==1){
        unsigned mhz,period,hz,session,claim;used=0;
        if(sscanf(line,"SDRSTREAM start 1 %u %u %u %u %u%n",&mhz,&period,&hz,&session,&claim,&used)==5 && !line[used] &&
           mhz==(unsigned)st->p4.tune && period==13 && hz==128 && session && claim){
            st->p4.session=session;st->p4.claim=claim;st->p4.ready=1;st->p4.shot=0;
        }
    }
    unsigned running,sequence,produced,delivered,dropped,missed,errors,queued;
    used=0;
    if(sscanf(line,"SDRSTREAM stop %u %u %u %u %u %u %u %u%n",&running,&sequence,
        &produced,&delivered,&dropped,&missed,&errors,&queued,&used)==8 && !line[used] &&
        !running && !queued)st->stopped=1;
    if(strstr(line,"SDRSTREAM error") || strstr(line,"SDR result=-") || strstr(line,"Unknown command")){
        st->p4.failed=1;snprintf(st->note,sizeof st->note,"P4 SDR service unavailable or stream failed.");
    }
}
void sdr_p4_prompt(sdr_t *st)
{
    if(st->p4.phase==5){
        if(!st->p4.ready){st->p4.failed=1;snprintf(st->note,sizeof st->note,"This P4 firmware does not provide binary SDR spectra.");return;}
        st->p4.phase=4;st->state=SDR_RUNNING;st->p4.progress=st->now;
    }else if(st->p4.phase==1){
        if(!st->p4.ready){st->p4.failed=1;return;}
        char command[64];snprintf(command,sizeof command,"echo sdr stream binary 10000 %d",st->p4.nfft);
        sdr_link_command(st,command);st->pending=0;st->p4.phase=2;st->p4.progress=st->now;
    }else if(st->p4.phase==2 || st->p4.phase==3){
        if(!st->stopped){st->p4.failed=1;return;}
        st->p4.phase=4;st->p4.claim=0;st->p4.progress=st->now;
    }
}
void sdr_p4_stop(sdr_t *st)
{
    if(st->p4.iq_rate && st->p4.phase==3)return;
    if(st->p4.phase==2 || st->p4.phase==3){if(st->p4.claim)p4_ack(st,0);st->p4.phase=3;st->p4.progress=st->now;}
    else if(st->p4.phase!=4){sdr_link_command(st,"echo sdr stream stop");st->p4.phase=3;}
}
/** @brief Average Hann-windowed block powers, retaining the received I+jQ orientation. */
static void p4_iq_spectrum(const uint8_t *samples,unsigned n,uint8_t *bins)
{
    double power[256]={0},re[256],im[256],sum=0;
    const double pi=3.14159265358979323846;
    for(unsigned block=0;block<1024/n;block++){
        sum=0;
        for(unsigned k=0;k<n;k++){
            double window=.5-.5*cos(2*pi*k/(n-1));sum+=window;
            uint32_t word=p4_get(samples+4*(block*n+k));
            re[k]=(int16_t)word*window;im[k]=(int16_t)(word>>16)*window;
        }
        for(unsigned k=1,j=0;k<n;k++){
            unsigned bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;
            if(k<j){double t=re[k];re[k]=re[j];re[j]=t;t=im[k];im[k]=im[j];im[j]=t;}
        }
        for(unsigned length=2;length<=n;length<<=1){
            double angle=-2*pi/length,wr0=cos(angle),wi0=sin(angle);
            for(unsigned base=0;base<n;base+=length){
                double wr=1,wi=0;
                for(unsigned k=0;k<length/2;k++){
                    unsigned a=base+k,b=a+length/2;double tr=wr*re[b]-wi*im[b],ti=wr*im[b]+wi*re[b];
                    re[b]=re[a]-tr;im[b]=im[a]-ti;re[a]+=tr;im[a]+=ti;
                    double next=wr*wr0-wi*wi0;wi=wr*wi0+wi*wr0;wr=next;
                }
            }
        }
        for(unsigned k=0;k<n;k++)power[(k+n/2)%n]+=(re[k]*re[k]+im[k]*im[k])/(sum*sum*(1024/n));
    }
    for(unsigned k=0;k<n;k++){double db=power[k]>1?20*log10(power[k]):0;bins[k]=(uint8_t)(db>255?255:db);}
}
/** @brief Validate a contiguous sample frame before rendering or acknowledging its delivery. */
static void p4_iq_packet(sdr_t *st,const uint8_t *p,unsigned length)
{
    if(length!=4180 || memcmp(p,"SDRI",4) || !st->p4.ready)goto bad;
    uint32_t shot=p4_get(p+24),rate=p4_get(p+32),tick=p4_get(p+52);
    uint64_t offset=(uint64_t)p4_get(p+44)|((uint64_t)p4_get(p+48)<<32);
    if(p4_get(p+4)!=1 || p4_get(p+8)!=length || p4_get(p+12)!=1 || !shot ||
       p4_get(p+16)!=st->p4.session || p4_get(p+20)!=st->p4.claim || p4_get(p+28)!=(unsigned)st->p4.tune ||
       rate!=(unsigned)st->p4.iq_rate || p4_get(p+36)!=128 || p4_get(p+40)!=1024 || p4_get(p+56) || p4_get(p+60) ||
       p4_get(p+64)!=(rate==3125?70656u:5120u) || p4_get(p+68)!=(rate==3125?68479u:4991u) || p4_get(p+76) ||
       p4_get(p+4176)!=p4_hash(p,4176) || offset!=st->p4.sample_offset ||
       (st->p4.shot && (shot!=st->p4.shot+1 || (uint32_t)(tick-st->p4.tick)>=0x80000000u)))goto bad;
    uint32_t hash=2166136261u;for(unsigned i=0;i<1024;i++)hash=(hash^p4_get(p+80+4*i))*16777619u;
    if(hash!=p4_get(p+72))goto bad;
    st->p4.shot=shot;st->p4.tick=tick;st->p4.sample_offset+=1024;st->p4.progress=st->now;
    if(st->p4.phase==2){
        uint8_t bins[256];char line[640],metadata[240];unsigned n=(unsigned)st->p4.nfft;
        if(n!=64 && n!=128 && n!=256)goto bad;
        p4_iq_spectrum(p+80,n,bins);
        int at=snprintf(line,sizeof line,"SPEC %d %u 0 %u ",st->p4.tune,rate,n);
        for(unsigned k=0;k<n;k++)at+=snprintf(line+at,sizeof line-(size_t)at,"%02x",bins[k]);
        snprintf(metadata,sizeof metadata,"# P4 contiguous-IQ session=%u claim=%u shot=%u sample_offset=%llu rate=%u format=ci16_le rf_qualified=0",
            st->p4.session,st->p4.claim,shot,(unsigned long long)offset,rate);
        st->model.clock=(double)st->now/1e6;sdr_trigger_line(st,metadata,0);
        int took=sdr_model_line(&st->model,line);if(took>=0)sdr_trigger_line(st,line,took==1);
        if(took==1){st->last_frame=st->now;sdr_observe(st);st->rate_count++;st->dirty=1;}
        snprintf(st->note,sizeof st->note,"P4/C6 contiguous I/Q: %u pairs/s, %llu samples. Relative levels; RF uncalibrated.",rate,(unsigned long long)st->p4.sample_offset);
        p4_ack(st,shot);
    }
    return;
bad:
    st->model.rejected++;st->p4.failed=1;
    snprintf(st->note,sizeof st->note,"Invalid or discontinuous P4 I/Q; acquisition stopped.");
    if(st->p4.claim)p4_ack(st,0);
}
/** @brief Validate one spectrum before updating traces or acknowledging delivery. */
static void p4_packet(sdr_t *st,const uint8_t *p,unsigned length)
{
    if(st->p4.iq_rate){p4_iq_packet(st,p,length);return;}
    if(length<148 || length>340 || memcmp(p,"SDRB",4))goto bad;
    uint32_t n=p4_get(p+40),shot=p4_get(p+24),tick=p4_get(p+56),drops=p4_get(p+60),missed=p4_get(p+64);
    if(p4_get(p+4)!=1 || p4_get(p+8)!=length || p4_get(p+12)!=(st->p4.continuous?7u:5u) ||
       p4_get(p+16)!=st->p4.session || p4_get(p+20)!=st->p4.claim || !shot ||
       p4_get(p+28)!=(unsigned)st->p4.tune || p4_get(p+32)!=80000000 || p4_get(p+36)!=128 ||
       (n!=64 && n!=128 && n!=256) || n!=(unsigned)st->p4.nfft || length!=84+n ||
       p4_get(p+44)!=1024/n || p4_get(p+48)>1024 || p4_get(p+length-4)!=p4_hash(p,length-4) ||
       (st->p4.shot && (shot<=st->p4.shot || drops<st->p4.dropped || missed<st->p4.missed || (uint32_t)(tick-st->p4.tick)>=0x80000000u)))goto bad;
    st->p4.shot=shot;st->p4.tick=tick;st->p4.dropped=drops;st->p4.missed=missed;st->p4.progress=st->now;
    if(st->p4.phase==2){
        char line[640];int at=snprintf(line,sizeof line,"SPEC %d 80000000 0 %u ",st->p4.tune,n);
        for(unsigned i=0;i<n;i++)at+=snprintf(line+at,sizeof line-(size_t)at,"%02x",p[80+i]);
        st->model.clock=(double)st->now/1e6;
        char metadata[240];
        snprintf(metadata,sizeof metadata,"# P4 selected-window session=%u claim=%u shot=%u tick=%u dropped=%u missed=%u clipped=%u nominal_rate=80000000 rf_qualified=0",
                 st->p4.session,st->p4.claim,shot,tick,drops,missed,p4_get(p+48));
        sdr_trigger_line(st,metadata,0);
        int took=sdr_model_line(&st->model,line);if(took>=0)sdr_trigger_line(st,line,took==1);
        if(took==1){st->last_frame=st->now;sdr_observe(st);st->rate_count++;st->dirty=1;}
        snprintf(st->note,sizeof st->note,"P4/C6 selected windows; uncalibrated. Dropped %u, missed %u.",drops,missed);
        p4_ack(st,shot);
    }else if(st->p4.phase==3)p4_ack(st,0);
    return;
bad:
    st->model.rejected++;st->p4.failed=1;
    snprintf(st->note,sizeof st->note,"Invalid P4 spectrum; acquisition stopped.");
    if(st->p4.claim)p4_ack(st,0);
}
int sdr_p4_byte(sdr_t *st,unsigned char byte)
{
    if(byte==0xc0){
        if(st->p4.rx_state==2 && st->p4.used && !st->p4.escaped)p4_packet(st,st->p4.packet,st->p4.used);
        st->p4.rx_state=1;st->p4.used=st->p4.escaped=0;return 1;
    }
    if(st->p4.rx_state==1){st->p4.rx_state=byte==0xf8?2:0;if(st->p4.rx_state)return 1;}
    if(st->p4.rx_state==3)return 1;
    if(st->p4.rx_state!=2)return 0;
    if(st->p4.escaped){
        st->p4.escaped=0;
        if(byte==0xdc)byte=0xc0;else if(byte==0xdd)byte=0xdb;else if(byte==0xde)byte=0;
        else{st->p4.rx_state=3;return 1;}
    }else if(byte==0xdb){st->p4.escaped=1;return 1;}
    if(st->p4.used==sizeof st->p4.packet){st->p4.rx_state=3;st->rx_overflows++;return 1;}
    st->p4.packet[st->p4.used++]=byte;return 1;
}
void sdr_p4_tick(sdr_t *st)
{
    if(st->state!=SDR_RUNNING)return;
    int valid=!st->model.sweep && sdr_acquisition_valid(st);
    if(st->p4.phase==2 && (st->paused || !valid || st->model.tune!=st->p4.tune || st->model.nfft!=st->p4.nfft))sdr_p4_stop(st);
    if(st->p4.phase==4 && !st->paused && valid){
        char cmd[64];st->p4.tune=st->model.tune;st->p4.nfft=st->model.nfft;
        st->p4.ready=st->stopped=0;st->p4.phase=st->p4.iq_rate?2:1;st->p4.progress=st->now;
        if(st->p4.iq_rate)snprintf(cmd,sizeof cmd,"echo sdr iqexport %d 10000 %d",st->p4.tune,st->p4.iq_rate);
        else snprintf(cmd,sizeof cmd,"echo sdr stream start %d 100",st->p4.tune);
        sdr_link_command(st,cmd);if(st->p4.iq_rate)st->pending=0;
    }
    if(st->p4.phase!=4 && st->now-st->p4.progress>5000000){st->p4.failed=1;snprintf(st->note,sizeof st->note,"P4 SDR stream timed out.");}
    if(!valid){snprintf(st->note,sizeof st->note,"P4 SDR requires a single view centered within 2412-2462 MHz at its negotiated rate.");st->dirty=1;}
    if(st->now-st->rate_at>=1000000){st->rate_hz=st->rate_count*1e6f/(float)(st->now-st->rate_at);st->rate_at=st->now;st->rate_count=0;}
}
