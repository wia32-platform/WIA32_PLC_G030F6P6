/* Deterministic host harness: a 1 ms "tick" every K iterations of VM_Run (via PORT_WDG_FEED hook).
 * Reproduces phase-locking between the tick and a task's loop, which a real-time signal timer cannot. */
#include "host_stubs.h"
static uint32_t K=100, stepc=0, simms=20000; static unsigned long long tot=0, sch=0; static unsigned lo[8],hi[8],nr=0;
static void dump_vars(void){ extern uint8_t *memory; const char*d=getenv("DUMP"); if(!d) return; char buf[4096]; strncpy(buf,d,sizeof buf-1); buf[sizeof buf-1]=0;
  for(char*t=strtok(buf,",");t;t=strtok(NULL,",")){ char*eq=strchr(t,'='); unsigned a=strtoul(eq?eq+1:t,0,0); if(eq)*eq=0; unsigned v=(memory[a]<<24)|(memory[a+1]<<16)|(memory[a+2]<<8)|memory[a+3]; fprintf(stderr,"%s=%u ",eq?t:"",v);} fprintf(stderr,"\n"); }
void host_step(void){ tot++; { uint32_t p=PC; for(unsigned i=0;i<nr;i++) if(p>=lo[i]&&p<hi[i]){sch++;break;} } if(++stepc>=K){ stepc=0; VM_Tick1ms(); if(cpu.Time>=simms){ fflush(stdout); dump_vars(); if(nr) fprintf(stderr,"SCHED steps=%llu total=%llu share=%.1f%%\n",sch,tot,100.0*sch/tot); _exit(0);} } }
int main(int argc,char**argv){
  K=atoi(argv[2]); simms=atoi(argv[3]); { const char*e=getenv("SCHED"); if(e){ char b[256]; strncpy(b,e,255); b[255]=0; for(char*t=strtok(b,",");t&&nr<8;t=strtok(NULL,",")){ sscanf(t,"%u-%u",&lo[nr],&hi[nr]); nr++; } } }
  if(!host_map_flash()) return 1;
  FILE*fp=fopen(argv[1],"rb"); static uint8_t b[65536]; fread(b,1,sizeof b,fp); fclose(fp);
  if(FLASH_IMG_SaveImage(b+32,*(uint32_t*)(b+8),*(uint32_t*)(b+12),*(uint32_t*)(b+16))) return 3;
  IO_Init(); InitInstruction(); initSystem(); VM_Run(); return 0; }
