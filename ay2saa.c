/* Single AY/YM2149 -> SAA1099, VGM 1.71, 44100 Hz timeline. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include <process.h>
#include <zlib.h>

typedef uint8_t byte;
typedef uint32_t u32;
#define SAA 8000000u
#define LIMIT (128u<<20)
static FILE *out;
static int reference,ymtype;
static byte ay[16]; static int last[32];
static u32 hz,now,looppos,looptime;
static int step,dirty=1;
static double phase;
static char temp[MAX_PATH];
static void cleanup(void){if(*temp) DeleteFileA(temp);}
static void fail(const char *msg){fprintf(stderr,"ay2saa: %s\n",msg);exit(1);}
static void check(int ok){if(!ok) fail("invalid, truncated or unsupported stream");}
static u32 le(const byte *p){return p[0]|p[1]<<8|p[2]<<16|(u32)p[3]<<24;}
static u32 be(const byte *p){return p[3]|p[2]<<8|p[1]<<16|(u32)p[0]<<24;}
static unsigned word(const byte *p){return p[0]+256*p[1];}
static void put32(byte *p,u32 x){for(int i=0;i<4;i++,x>>=8)p[i]=x;}
static void emit(int reg,int val){
    if(last[reg]!=val){
        fputc(0xbd,out); fputc(reg,out); fputc(val,out);
        last[reg]=val;
    }
}
static void mark(void){
    looppos=ftell(out)-0x1c; looptime=now;
    memset(last,255,sizeof last);
    dirty=1;
}
static void pitch(byte *s,int c,double freq){
    double div=SAA/(512.0*freq);
    int o=0;
    while(o<7 && div<255.75){div*=2;o++;}
    int f=511-(int)(div+0.5);
    s[8+c]=f<0?0:f>255?255:f;
    s[16+c/2]|=o<<(4*(c%2));
}
static int env(void){
    int shape=ay[13], up=shape&4, pos=step&15;
    if(step>=16){
        if(!(shape&8))return 0;
        if(shape&1)return (!!up ^ !!(shape&2))?15:0;
        if(shape&2)up=!up;
    }
    return up?pos:15-pos;
}
/* Layout letters denote left/centre/right, independent of SAA slot. */
static int pan[3]={0,1,2}, sam,mono,trigger,soft,force_soft;
static int voice[3]={0,1,2};
static byte stereo(int j,int level){
    static const byte side[16]={0,1,1,1,1,1,2,2,2,3,4,5,6,8,10,12};
    static const byte centre[16]={0,1,1,1,1,0x11,0x11,0x11,
                                  0x11,0x22,0x22,0x33,0x44,0x55,0x77,0x88};
    int a=side[level],b=sam?0:(a+2)/4;
    if(mono)return a*17;
    if(pan[j]==1)return sam?centre[level]:((a*3+2)/4)*17;
    return pan[j]==0?a+16*b:16*a+b;
}
static int gate(int j,int noise){return !(ay[7]&(1<<(j+3*noise)));}
static void sync_chip(void){
    byte s[32]={0};
    static const int slot[]={2,5,3};
    static const byte shapes[]={0x84,0x84,0x84,0x84,0x8c,0x8c,0x8c,0x8c,
                                0x86,0x84,0,0,0x8e,0,0x8a,0x8c};
    unsigned ep=word(ay+11);
    double clock=ep?hz/(32.0*ep):0;
    int shape=shapes[ay[13]&15];
    int can_hw=!force_soft && shape && clock>=30.58 && clock<=7812.5;
    /* At a retrigger, compare all six assignments. Favour independent
       envelope clocks, then variable noise, then oscillator continuity. */
    if(trigger && can_hw){
        static const int orders[6][3]={{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
        int best=-1000,pick=0;
        for(int i=0;i<6;i++){
            const int *r=orders[i];
            int a=r[0],b=r[1],c=r[2];
            int e0=!!(ay[8+a]&16),e1=!!(ay[8+b]&16);
            int busy=(ay[8+c]&31) && (gate(c,0)||e0||!gate(c,1));
            int score=40*e0+35*(e1&&!busy);
            if((ay[6]&31)>8 && gate(b,1) && (ay[8+b]&31)
               && gate(c,0) && (ay[8+c]&31))score-=10;
            for(int k=0;k<3;k++)if(r[k]!=voice[k])score-=3;
            if(score>best){best=score;pick=i;}
        }
        memcpy(voice,orders[pick],sizeof voice);
    }
    int third=voice[2],used=ay[8+third]&31;
    int ct=used && gate(third,0),cn=used && gate(third,1);
    int dc=(used&16) && !ct && !cn;
    /* The MAME core applies envelopes to the entire three-channel group.
       Do not restart an envelope part-way through a software segment. */
    for(int g=0;g<2;g++){
        int j=voice[g];
        if(can_hw &&
           (ay[8+j]&16) && (trigger || last[24+g]==shape) &&
           !(g && (ct || dc || (cn && s[24])))){
            pitch(s,1+3*g,clock);
            s[24+g]=shape;
        }
    }
    /* Keep idle envelope clocks fast so MAME releases its previous gain. */
    if(!s[24])pitch(s,1,7812.5);
    if(!s[25])pitch(s,4,7812.5);
    int n=ay[6]&31;
    double noise=hz/(16.0*(n?n:1));
    int fixed=noise>44194?0:noise>22097?1:2;
    int mode=noise<15625?3:fixed;
    int rightmode=ct?fixed:mode;
    s[22]=mode|(rightmode<<4);
    if(mode==3)pitch(s,0,noise/2);
    if(rightmode==3)pitch(s,3,noise/2);
    soft=0;
    for(int k=0;k<3;k++){
        int j=voice[k],c=slot[k],v=ay[8+j]&31;
        int tone=gate(j,0),noise_on=gate(j,1);
        if(!v || !(tone||noise_on||(v&16)))continue;
        int hw=k<2 && s[24+k];
        if((v&16) && !hw)soft=1;
        byte amp=stereo(j,(v&16)?(hw?15:env()):v);
        /* Both AY gates open permanently: volume itself is the waveform.
           VB handles this as envelope output or direct amplitude DAC. */
        if(!tone && !noise_on)s[c]=amp;
        if(tone){
            int p=word(ay+2*j)&4095;
            pitch(s,c,hz/(16.0*(p?p:1)));
            s[20]|=1<<c;
            s[c]=amp;
        }
        if(noise_on){
            int nc=k==2 && !s[24]?1:c;
            s[21]|=1<<nc;
            s[nc]=amp;
        }
    }
    for(int i=0;i<6;i++)emit(i+8,s[i+8]);
    for(int i=16;i<=22;i++)if(i!=19)emit(i,s[i]);
    for(int i=24;i<=25;i++){
        if(trigger && s[i])emit(i,0); /* VB reloads immediately on rising enable */
        emit(i,s[i]);
    }
    for(int i=0;i<6;i++)emit(i,s[i]);
    trigger=dirty=0;
}
static void regwrite(int r,byte v){
    if(r&128)fail("dual AY is not supported");
    check(r<16);
    if(reference){fputc(0xa0,out);fputc(r,out);fputc(v,out);}
    if(r==13){phase=0;step=0;trigger=1;}
    ay[r]=v;dirty=1;
}
static u32 recover_loop=UINT32_MAX;
static void wait_samples(u32 count){
    if(!looppos && recover_loop>=now && recover_loop-now<count){
        u32 before=recover_loop-now;
        recover_loop=UINT32_MAX;
        if(before)wait_samples(before);
        mark();
        count-=before;
    }
    check(count<=44100u*7200-now);
    double tick=44100.0*16*(word(ay+11)?word(ay+11):0.5)/hz;
    while(count){
        if(!reference && dirty)sync_chip();
        u32 n=count>65535?65535:count;
        if(soft && !(step>=16 && (ay[13]&9)!=8)){
            int next=(int)ceil((1-phase)*tick);
            if(next<8)next=8;
            if(n>(u32)next)n=next;
        }
        if(n==882)fputc(0x63,out);
        else if(n==735)fputc(0x62,out);
        else if(n<=16)fputc(0x70+n-1,out);
        else {fputc(0x61,out);fputc(n&255,out);fputc(n>>8,out);}
        now+=n;count-=n;
        phase+=n/tick;
        int ticks=(int)phase;
        phase-=ticks;
        if(ticks){
            int prev=env();
            step+=ticks;
            if(step>=32)step=(ay[13]&9)==8?step%32:16;
            if(prev!=env() && soft)dirty=1;
        }
    }
}
static void vgm(byte *d,size_t len){
    check(len>=0x78);
    size_t i=0x34ull+le(d+0x34),loop=le(d+28)?28ull+le(d+28):0;
    size_t tag=20ull+le(d+20);
    if(loop && loop>=tag && tag+12<=len && !memcmp(d+tag,"Gd3 ",4)){
        check(le(d+32)>0 && le(d+32)<=le(d+24));
        recover_loop=le(d+24)-le(d+32);
        fprintf(stderr,"Invalid loop offset, using sample %u\n",recover_loop);
        loop=SIZE_MAX;
    }
    ymtype=i>0x78 && len>0x78 && d[0x78]==0x10;
    hz=le(d+0x74);
    check(i>=0x78 && hz>=100000 && hz<=20000000);
    int writes=0;
    while(i<len){
        /* Local ZXTune writer omits 66 before GD3. */
        if(i==20ull+le(d+20) && i+12<=len && !memcmp(d+i,"Gd3 ",4)){
            check(writes && (!loop||looppos));return;
        }
        if(i==loop)mark();
        int cmd=d[i++];
        switch(cmd){
        case 0x66:check(writes && (!loop||looppos));return;
        case 0xa0:check(i+2<=len);regwrite(d[i],d[i+1]);i+=2;writes++;break;
        case 0x61:check(i+2<=len);wait_samples(word(d+i));i+=2;break;
        case 0x62:wait_samples(735);break;
        case 0x63:wait_samples(882);break;
        default:
            if(cmd>=0x70 && cmd<=0x7f)wait_samples(cmd-0x6f);
            else {fprintf(stderr,"command %02X at %zx\n",cmd,i-1);fail("expected AY-only VGM");}
        }
    }
    fail("missing VGM end");
}
static void ym(byte *d,size_t len){
    size_t i=4;
    u32 frames,rate=50,loop=0,cols=14,inter=1;
    ymtype=1;hz=2000000;
    if(!memcmp(d,"YM5!",4)||!memcmp(d,"YM6!",4)){
        check(len>=34 && !memcmp(d+4,"LeOnArD!",8));
        frames=be(d+12);inter=be(d+16)&1;cols=16;
        if(d[20]||d[21])fail("YM digidrums unsupported");
        hz=be(d+22);rate=d[26]*256+d[27];loop=be(d+28);
        i=34+d[32]*256+d[33];
        for(int k=0;k<3;k++){while(i<len && d[i])i++;check(i<len);i++;}
    }else{
        if(!memcmp(d,"YM3b",4)){check(len>=8);len-=4;loop=be(d+len);if(loop>len/14)loop=le(d+len);}
        else check(!memcmp(d,"YM3!",4));
        check((len-i)%14==0);
        frames=(len-i)/14;
    }
    check(rate && rate<=44100 && hz>=100000 && hz<=20000000 && frames<=(len-i)/cols);
    for(u32 t=0;t<frames;t++){
        if(t && t==loop)mark();
        for(u32 r=0;r<14;r++){
            byte v=d[i+(inter?r*frames+t:t*cols+r)];
            if(r!=13 || v!=255)regwrite(r,v);
        }
        wait_samples((t+1ull)*44100/rate-now);
    }
}
static byte *load(const char *name,size_t *len){
    gzFile f=gzopen(name,"rb");
    if(!f)fail("cannot open input");
    byte *data=malloc(LIMIT);
    if(!data)fail("out of memory");
    int n=gzread(f,data,LIMIT);
    check(n>=4 && (unsigned)n<LIMIT && gzclose(f)==Z_OK);
    *len=n;
    return data;
}
static const char *tracker(const char *name){
    const char *exe=getenv("ZXTUNE_VGM");
    char helper[MAX_PATH]={0};
    if(!exe && GetModuleFileNameA(NULL,helper,MAX_PATH)<MAX_PATH){
        char *slash=strrchr(helper,'\\');
        if(slash && slash-helper+sizeof "\\test_vgm_simple.exe"<=MAX_PATH){
            strcpy(slash+1,"test_vgm_simple.exe");
            if(GetFileAttributesA(helper)!=INVALID_FILE_ATTRIBUTES)exe=helper;
        }
    }
    if(!exe)exe="E:/working/vscode-projects/modizer-libs/libzxtune/win32_player/build/bin/test_vgm_simple.exe";
    char dir[MAX_PATH],a[1024],b[1024],c[1024];
    DWORD n=GetTempPathA(MAX_PATH,dir);
    check(n && n<MAX_PATH && strlen(name)<1000 && strlen(exe)<1000);
    check(GetTempFileNameA(dir,"ays",0,temp)!=0);
    atexit(cleanup);
    sprintf(a,"\"%s\"",exe);sprintf(b,"\"%s\"",name);sprintf(c,"\"%s\"",temp);
    if(_spawnl(_P_WAIT,exe,a,b,"7200",c,NULL)!=0)fail("ZXTune failed; check ZXTUNE_VGM");
    return temp;
}
/* Windows tar uses libarchive. Stream the single YM member without
   extracting filenames from the archive onto disk. */
static byte *unpack(char *src,size_t *len){
    char exe[MAX_PATH],cmd[1024];
    UINT n=GetSystemDirectoryA(exe,MAX_PATH);
    check(n && n<MAX_PATH-10);
    strcat(exe,"\\tar.exe");
    snprintf(cmd,sizeof cmd,"\"%s\" -xOf \"%s\"",exe,src);
    SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};
    HANDLE rd,wr;
    check(CreatePipe(&rd,&wr,&sa,0));
    check(SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0));
    STARTUPINFOA si={0};
    PROCESS_INFORMATION pi={0};
    si.cb=sizeof si;
    si.dwFlags=STARTF_USESTDHANDLES;
    si.hStdOutput=wr;si.hStdError=GetStdHandle(STD_ERROR_HANDLE);
    si.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
    if(!CreateProcessA(exe,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi))
        fail("Windows tar.exe unavailable");
    CloseHandle(wr);
    byte *data=malloc(LIMIT);
    check(data!=NULL);
    size_t used=0;
    DWORD got,status;
    while(used<LIMIT && ReadFile(rd,data+used,65536<LIMIT-used?65536:LIMIT-used,&got,NULL) && got)
        used+=got;
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess,INFINITE);
    check(GetExitCodeProcess(pi.hProcess,&status) && !status);
    CloseHandle(pi.hProcess);CloseHandle(pi.hThread);
    check(used>=4 && used<LIMIT && !memcmp(data,"YM",2));
    *len=used;
    return data;
}
int main(int argc,char **argv){
    if(argc>1 && !strcmp(argv[1],"--ay-reference")){reference=1;argv++;argc--;}
    if(argc>1 && !strcmp(argv[1],"--soft")){force_soft=1;argv++;argc--;}
    if(argc==5 && !strcmp(argv[1],"--stereo")){
        char *layout=argv[2];
        mono=!_stricmp(layout,"mono");
        sam=!_stricmp(layout,"sam");
        if(sam)layout="CBA";
        if(!mono){
            int mask=0;
            if(strlen(layout)!=3)fail("expected ABC permutation, sam or mono");
            for(int i=0;i<3;i++){
                int j=(layout[i]&~32)-'A';
                if(j<0 || j>2 || mask&(1<<j))fail("invalid layout");
                mask|=1<<j;pan[j]=i;
            }
        }
        argv+=2;argc-=2;
    }
    if(argc!=3){fprintf(stderr,"Usage: ay2saa [--ay-reference] [--soft] [--stereo ABC|ACB|sam|mono] input.pt2|pt3|ym|vgm|vgz output.vgm\n");return 2;}
    char src[MAX_PATH],dst[MAX_PATH];
    DWORD x=GetFullPathNameA(argv[1],MAX_PATH,src,NULL),y=GetFullPathNameA(argv[2],MAX_PATH,dst,NULL);
    check(x && y && x<MAX_PATH && y<MAX_PATH && _stricmp(src,dst));
    size_t len;
    byte *d=load(argv[1],&len);
    if(memcmp(d,"Vgm ",4) && memcmp(d,"YM",2)){
        int lha=len>7 && !memcmp(d+2,"-lh",3);
        free(d);
        d=lha?unpack(src,&len):load(tracker(src),&len);
    }
    out=tmpfile();
    if(!out)fail("temporary file unavailable");
    byte header[256]={0};
    fwrite(header,1,256,out);
    if(!reference){emit(28,2);emit(28,1);}
    if(!memcmp(d,"Vgm ",4))vgm(d,len);else ym(d,len);
    free(d);
    check(now>0 && (!looppos||looptime<now));
    fputc(0x66,out);
    long size=ftell(out);
    check(size>256 && !ferror(out) && !fflush(out));
    memcpy(header,"Vgm ",4);
    put32(header+4,size-4);put32(header+8,0x171);
    put32(header+24,now);put32(header+28,looppos);
    if(looppos)put32(header+32,now-looptime);
    put32(header+0x34,0xcc);
    if(reference){put32(header+0x74,hz);header[0x78]=ymtype?16:0;}
    else put32(header+0xc8,SAA);
    check(!fseek(out,256,SEEK_SET));
    FILE *f=fopen(dst,"wb");
    if(!f)fail("cannot open output");
    check(fwrite(header,1,256,f)==256);
    byte buf[8192];
    size_t n;
    while((n=fread(buf,1,sizeof buf,out)))check(fwrite(buf,1,n,f)==n);
    check(!ferror(out) && !fclose(f));
    fclose(out);
    if(reference)printf("AY reference, %.3f s\n",now/44100.);
    else printf("AY %u Hz -> SAA1099 %u Hz, %.3f s, %ld bytes\n",hz,SAA,now/44100.,size);
    return 0;
}




