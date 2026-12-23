/* Host (x86) harness for the WIA VM core: real core code, stub port.
 * Flash image area is mmap'ed at FLASH_IMG_START_ADDRESS, GPIO registers at 0x50000000.
 * A 1 ms ITIMER_REAL signal plays the SysTick interrupt (VM_Tick1ms). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <unistd.h>
#include <stdint.h>
#include "vm_port.h"
#include "CPU.h"
#include "io.h"
#include "flash_img.h"
#include "port_rtc.h"

static sigset_t blk;
uint32_t Port_IrqSave(void){ sigset_t o; sigprocmask(SIG_BLOCK,&blk,&o); return sigismember(&o,SIGALRM); }
void Port_IrqRestore(uint32_t s){ if(!s) sigprocmask(SIG_UNBLOCK,&blk,NULL); }
static volatile uint32_t edges[32]; static uint32_t lastA, lastB;
static void on_alrm(int s){ (void)s; VM_Tick1ms();
  volatile uint32_t *a=(uint32_t*)0x50000014,*b=(uint32_t*)0x50000414; uint32_t x=*a,y=*b;
  uint32_t d=(x^lastA); for(int i=0;i<16;i++) if(d&(1u<<i)) edges[i]++; if((y^lastB)&0x40) edges[16]++; lastA=x; lastB=y; }
void Port_Tick1msStart(void){
  struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_handler=on_alrm; sigaction(SIGALRM,&sa,NULL);
  struct itimerval it={{0,1000},{0,1000}}; setitimer(ITIMER_REAL,&it,NULL);
}
void indicate(void){}
void host_step(void){}   /* PORT_WDG_FEED hook: unused here, the tick comes from a real-time timer */
uint8_t Port_RtcGet(PortRtcTime*t){(void)t;return 1;} uint8_t Port_RtcSet(const PortRtcTime*t){(void)t;return 1;} uint8_t Port_RtcStatus(void){return 0;}
/* flash */
uint8_t FLASH_IMG_AreaPresent(void){return 1;}
void FLASH_IMG_Unlock(void){} void FLASH_IMG_Lock(void){}
uint8_t FLASH_IMG_EraseSector(void){ memset((void*)FLASH_IMG_START_ADDRESS,0xFF,FLASH_IMG_MAX_SIZE); return 0; }
uint8_t FLASH_IMG_ProgramDoubleWords(uint32_t a,const uint8_t*s,uint32_t n,uint8_t z){
  uint32_t end=FLASH_IMG_START_ADDRESS+FLASH_IMG_MAX_SIZE; if(a<FLASH_IMG_START_ADDRESS||a+n>end) return 1;
  if(z) memset((void*)a,0,n); else memcpy((void*)a,s,n); return 0; }
/* io / adc */
static volatile uint32_t outs, ins;
void IO_HwInit(void){} uint32_t IO_ReadInputsRaw(void){return ins;} uint32_t IO_ReadOutputs(void){return outs;}
void IO_WriteOutputs(uint32_t v){outs=v;} void IO_SetOutputs(uint32_t m){outs|=m;} void IO_ClearOutputs(uint32_t m){outs&=~m;}
void IO_ToggleOutputs(uint32_t m){outs^=m;} void IO_OutputsOff(void){outs=0;}
void ADC_Tick1ms(void){} uint16_t ADC_Get(uint8_t a){return 1000+a;} uint32_t ADC_GetMilliVolts(uint8_t a){return 800+a;} uint32_t ADC_GetVddaMilliVolts(void){return 3300;}
int uart_send_byte(uint8_t b){ putchar(b); return 0; }

static void fin(int s){ (void)s; fflush(stdout);
  volatile uint32_t *gpa=(uint32_t*)0x50000014, *gpb=(uint32_t*)0x50000414;
  {extern uint8_t *memory; fprintf(stderr,"\n[host] vm[58..73]=%02x%02x%02x%02x %02x%02x%02x%02x\n",memory[58],memory[59],memory[60],memory[61],memory[62],memory[63],memory[64],memory[65]);}
  fprintf(stderr,"[host] edges: PA8=%u PA11=%u PA12=%u PB6=%u | must be 0: PA7=%u PA4=%u PA14=%u\n",edges[8],edges[11],edges[12],edges[16],edges[7],edges[4],edges[14]);
  fprintf(stderr,"\n[host] end: cpu.State=%u Time=%u ODRA=0x%08x ODRB=0x%08x\n",(unsigned)cpu.State,(unsigned)cpu.Time,*gpa,*gpb); _exit(0);}

int main(int argc,char**argv){
  if(argc<3){fprintf(stderr,"usage: host image.bin seconds\n");return 2;}
  void*f=mmap((void*)((uintptr_t)FLASH_IMG_START_ADDRESS&~(uintptr_t)0xFFF),FLASH_IMG_MAX_SIZE+0x2000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  void*g=mmap((void*)0x50000000,0x1000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  if(f==MAP_FAILED||g==MAP_FAILED){perror("mmap");return 1;}
  memset((void*)(uintptr_t)FLASH_IMG_START_ADDRESS,0xFF,FLASH_IMG_MAX_SIZE);
  if(getenv("HOST_IDR")) *(volatile uint32_t*)0x50000010 = strtoul(getenv("HOST_IDR"),0,0);   /* simulated GPIOA->IDR */
  FILE*fp=fopen(argv[1],"rb"); if(!fp){perror("open");return 1;}
  static uint8_t b[65536]; size_t n=fread(b,1,sizeof b,fp); fclose(fp);
  uint32_t isz=*(uint32_t*)(b+8), ro=*(uint32_t*)(b+12), ram=*(uint32_t*)(b+16);
  fprintf(stderr,"[host] image: size=%u ro_end=%u ram_need=%u (area max %u)\n",isz,ro,ram,(unsigned)FLASH_IMG_IMAGE_MAX);
  uint8_t rc=FLASH_IMG_SaveImage(b+32,isz,ro,ram);
  fprintf(stderr,"[host] FLASH_IMG_SaveImage rc=%u stage=%u\n",rc,(unsigned)g_flash_stage); if(rc) return 3;
  sigemptyset(&blk); sigaddset(&blk,SIGALRM);
  signal(SIGTERM,fin); signal(SIGINT,fin);
  IO_Init(); InitInstruction(); initSystem();
  fprintf(stderr,"[host] initSystem: cpu.State=%u (MODERUN=%u)\n",(unsigned)cpu.State,(unsigned)MODERUN_);
  /* stop after N seconds using a second timer: SIGTERM to self from a forked sleeper */
  if(fork()==0){ sleep(atoi(argv[2])); kill(getppid(),SIGTERM); _exit(0);}
  VM_Run(); return 0; }
