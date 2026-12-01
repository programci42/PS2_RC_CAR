"""P-036 (0.4.81): host test of the shared libmc owner (ee/wifi_seed.c) against a fake
libmc with one operation slot. The block between 'enum{MCP_NONE' and 'static int
seed_result' is taken from the current source, so the test always runs the real code."""
import os, subprocess, sys, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
HEAD = '#include <stdio.h>\n#include <stdlib.h>\n#define MC_NOWAIT 1\n#define WIFI_MC_WAIT_MS 2000\n#define WIFI_MC_TIMEOUT (-1000)\n#define WIFI_MC_NOT_ISSUED (-1001)\nstatic unsigned char mc_buffer[128];static int wiped;\nstatic void wipe(void*p,unsigned n){(void)p;(void)n;wiped++;}\n/* fake libmc: one slot; finish_after = sync polls until done (-1 never) */\nstatic int busy,poll_left,res,closes,last_close_fd;\nstatic int mcSync(int m,int*c,int*r){(void)m;*c=1;if(!busy)return -1;if(poll_left<0)return 0;if(poll_left>0){poll_left--;return 0;}busy=0;*r=res;return 1;}\nstatic int close_polls;\nstatic int mcClose(int fd){if(busy)return 5;closes++;last_close_fd=fd;busy=1;poll_left=close_polls;res=0;return 0;}\nstatic void DelayThread(int us){(void)us;}\nstatic int issue(int polls,int result){if(busy)return 7;busy=1;poll_left=polls;res=result;return 0;}\n#define T(x) do{if(!(x)){printf("MC_STATE_TEST FAIL line %d %s\\n",__LINE__,#x);exit(1);}}while(0)\n'
TAIL = '\nint main(void){unsigned w,t,rc,l;int r;\n /* normal op */\n T(wifi_mc_idle());T(wifi_mc_wait(issue(3,42),0,1)==42);\n /* ChatGPT #4082: open times out, later finishes with fd 3, close never finishes */\n close_polls=-1;T(wifi_mc_wait(issue(-1,0),1,2)==WIFI_MC_TIMEOUT);\n T(!wifi_mc_idle());                      /* open still running */\n poll_left=0;res=3;                        /* the open finishes now */\n T(!wifi_mc_idle());T(closes==1&&last_close_fd==3);   /* close issued, still pending */\n T(!wifi_mc_idle());T(!wifi_mc_idle());   /* close never finishes: never "recovered" */\n wifi_mc_status(&w,&t,&rc,&l,&r);T(w==1&&t==1&&rc==0);\n T(issue(0,0)==7);                         /* libmc still busy: nothing new can start */\n /* the close finally finishes: recovered, buffer wiped, card usable again */\n poll_left=0;T(wifi_mc_idle());wifi_mc_status(&w,&t,&rc,&l,&r);T(w==0&&rc==1&&wiped==1);\n T(wifi_mc_wait(issue(1,7),0,3)==7);\n /* busy library: the call returns the busy command (positive) -> not issued */\n T(wifi_mc_wait(5,0,4)==WIFI_MC_NOT_ISSUED);\n /* late non-open op: recovers when it finishes, no close */\n T(wifi_mc_wait(issue(-1,0),0,5)==WIFI_MC_TIMEOUT);T(!wifi_mc_idle());poll_left=0;res=-4;T(wifi_mc_idle());T(closes==1);\n printf("MC_STATE_TEST PASS late-open-close-owned busy-not-issued recovery\\n");return 0;}\n'
src = (ROOT / 'ee/wifi_seed.c').read_text(encoding='utf-8')
blk = src[src.index('enum{MCP_NONE'):src.index('/* 0.4.84 (ChatGPT #4100)')]
d = Path(tempfile.gettempdir())
(d / 'gate_mc_state.c').write_text(HEAD + blk + TAIL, encoding='utf-8')
b = subprocess.run([r'C:\msys64\mingw32\bin\gcc.exe', '-O1', '-Wall', '-o', str(d / 'gate_mc_state.exe'), str(d / 'gate_mc_state.c')],
                   capture_output=True, text=True, env=dict(os.environ, PATH=r'C:\msys64\mingw32\bin;' + os.environ.get('PATH', '')))
if b.returncode: print(b.stdout + b.stderr); sys.exit(1)
r = subprocess.run([str(d / 'gate_mc_state.exe')], capture_output=True, text=True)
print(r.stdout.strip()); sys.exit(r.returncode)
