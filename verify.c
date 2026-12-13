/* Test decoder for the subset written by ay2saa. */
#include <assert.h>
#include <stdio.h>
#ifdef VB
#include "emu/cores/saa1099_vb.c"
#define saa1099m_create saa1099v_create
#define saa1099m_reset saa1099v_reset
#define saa1099m_update saa1099v_update
#define saa1099m_destroy saa1099v_destroy
#define saa1099_control_w saa_write_addr
#define saa1099_data_w saa_write_data
#else
#include "emu/cores/saa1099_mame.c"
#endif
static unsigned read32(unsigned char *p){
    return p[0]+256*p[1]+65536*p[2]+16777216u*p[3];
}
int main(int argc,char **argv){
    for(int i=1;i<argc;i++){
        FILE *f=fopen(argv[i],"rb");
        unsigned char h[256];
        assert(f && fread(h,1,256,f)==256);
        assert(!memcmp(h,"Vgm ",4) && read32(h+0xc8)==8000000 && !read32(h+0x74));
        void *chip=saa1099m_create(8000000,62500);
        saa1099m_reset(chip);
        unsigned total=0,frac=0,active=0,peak=0,diff=0,hw=0;
        static DEV_SMPL a[100000],b[100000];
        DEV_SMPL *buf[]={a,b};
        for(;;){
            int c=fgetc(f);
            if(c==102)break;
            if(c==0xbd){
                int r=fgetc(f),v=fgetc(f);
                assert(r>=0 && r<=28 && v>=0);
                if((r==24 || r==25) && (v&128))hw++;
                saa1099_control_w(chip,r);saa1099_data_w(chip,v);
                continue;
            }
            unsigned n;
            if(c==97){n=fgetc(f); n+=256*fgetc(f);}
            else if(c==98)n=735;
            else if(c==99)n=882;
            else {assert(c>=112 && c<=127);n=c-111;}
            assert(n<=65535);
            total+=n;
            frac+=625*n;
            n=frac/441;frac%=441;
            saa1099m_update(chip,n,buf);
            for(unsigned j=0;j<n;j++){
                if(a[j]!=b[j])diff++;
                unsigned x=abs(a[j])+abs(b[j]);
                if(x)active++;
                if(x>peak)peak=x;
            }
        }
        assert(peak && total==read32(h+24) && ftell(f)==4+read32(h+4));
        printf("%s samples=%u active=%u peakLR=%u stereo=%u hw=%u\n",argv[i],total,active,peak,diff,hw);
        saa1099m_destroy(chip);
        fclose(f);
    }
}
