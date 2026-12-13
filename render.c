/* Render normalized AY or SAA files produced by ay2saa, one pass only. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include "emu/cores/saa1099_vb.c"
#include "emu/cores/ayintf.h"
#include "emu/cores/ay8910.h"

static void require(int ok){
    if(!ok){fprintf(stderr,"Expected normalized ay2saa VGM or writable WAV path\n");exit(1);}
}
static uint32_t get32(unsigned char *p){
    return p[0]+256*p[1]+65536*p[2]+16777216u*p[3];
}
static int next(FILE *f){int c=fgetc(f);require(c!=EOF);return c;}
static void put32(FILE *f,uint32_t x){require(fwrite(&x,4,1,f)==1);}
int main(int argc,char **argv){
    if(argc!=3){fprintf(stderr,"render input.vgm output.wav\n");return 2;}
    FILE *f=fopen(argv[1],"rb");
    unsigned char h[256];
    require(f && fread(h,1,256,f)==256 && !memcmp(h,"Vgm ",4) && get32(h+52)==204);
    unsigned hz=get32(h+116),total=get32(h+24);
    require(total && total<=44100*7200 && strcmp(argv[1],argv[2]));
    void *chip=NULL;
    unsigned rate=62500;
    if(hz){
        require(hz>=400000 && hz<=20000000);
        rate=ay8910_start(&chip,hz,h[120]==16?16:0,AY8910_ZX_STEREO);
        require(chip!=NULL);
        ay8910_reset(chip);
    }else{
        require(get32(h+200)==8000000);
        chip=saa1099v_create(8000000,rate);
        require(chip!=NULL);
        saa1099v_reset(chip);
    }
    FILE *w=fopen(argv[2],"wb");
    require(w!=NULL);
    fwrite("RIFF",1,4,w);put32(w,36+total*4);fwrite("WAVEfmt ",1,8,w);
    put32(w,16);put32(w,0x20001);put32(w,44100);put32(w,176400);
    put32(w,0x100004);fwrite("data",1,4,w);put32(w,total*4);
    unsigned count=0,frac=0;
    double dc[2]={0};
    static DEV_SMPL left[65536],right[65536];
    DEV_SMPL *buf[]={left,right};
    for(;;){
        int c=next(f);
        if(c==102)break;
        if(c==(hz?0xa0:0xbd)){
            int r=next(f),v=next(f);
            require(r<(hz?16:32));
            if(hz)ay8910_write_reg(chip,r,v);
            else {saa_write_addr(chip,r);saa_write_data(chip,v);}
            continue;
        }
        unsigned n;
        if(c==97){n=next(f);n+=256*next(f);}
        else if(c==98)n=735;
        else if(c==99)n=882;
        else{require(c>=112 && c<=127);n=c-111;}
        count+=n;require(count<=total);
        while(n){
            unsigned m=n>1024?1024:n;
            unsigned samples=(frac+rate*m)/44100;
            require(samples<=65536);
            if(hz)ay8910_update_one(chip,samples,buf);
            else saa1099v_update(chip,samples,buf);
            unsigned start=0;
            int16_t pcm[2048];
            for(unsigned i=0;i<m;i++){
                frac+=rate;
                unsigned end=start+frac/44100;frac%=44100;
                for(int k=0;k<2;k++){
                    double a=0;
                    for(unsigned j=start;j<end;j++)a+=buf[k][j];
                    a/=end-start;
                    dc[k]+=0.00285*(a-dc[k]);
                    a-=dc[k];
                    pcm[2*i+k]=(int16_t)fmax(-32768,fmin(32767,round(a)));
                }
                start=end;
            }
            require(fwrite(pcm,4,m,w)==m);
            n-=m;
        }
    }
    require(count==total && fclose(w)==0);
    fclose(f);
    if(hz)ay8910_stop(chip);else saa1099v_destroy(chip);
    return 0;
}
