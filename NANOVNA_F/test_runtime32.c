// SPDX-License-Identifier: GPL-3.0-or-later
// Test production acquisition and storage paths with RF, LCD and flash stubs.
#include <assert.h>
#include <stdio.h>
#define JM_HOST_TEST
static int unused_board_main(void);
#define main unused_board_main
#include "../NANOVNA_F_V2/dipstick.c"
#undef main

static unsigned reads, interrupt_at, failures, ack_phase, retries, writes;
static int generation, erase_ok, write_ok;
static bool prompt;
void rf_set_freq(uint32_t hz) { (void)hz; }
int rf_measure_s11(cf_t *g, uint32_t nsamp) {
  ++reads;
  if (failures) { --failures; g->re=NAN; g->im=0; return failures & 1; }
  g->re=generation; g->im=-generation; return 1;
}
static uint32_t clock_ms;
uint32_t now_ms(void) { return clock_ms; }
static int test_bat_mv, bat_reads;
int bat_hw32_mv(void) { ++bat_reads; return test_bat_mv; }
void delay_ms(uint32_t ms) { retries += ms==JM_RF_RETRY_MS; }
int buttons(void) {
  if (!prompt) return 0;
  ++ack_phase;
  if (ack_phase==4) prompt=false;
  return ack_phase==2 || ack_phase==3 ? BTN_MID : 0;
}
int touch_raw(int *x, int *y) { return reads==interrupt_at; }
void fill(int x,int y,int w,int h,uint16_t c) {}
void text(int x,int y,const dt_font_t *f,uint16_t fg,uint16_t bg,int align,const char *s) {
  if (!strcmp(s,"RF sample failed")) { prompt=true; ack_phase=0; }
}
int flash2_erase(uint32_t addr,uint32_t len) { return erase_ok; }
int flash2_write(uint32_t addr,const void *buf,uint32_t len) { ++writes;
  if (addr==CONFIG_ADDR && write_ok) {
    assert(len==sizeof jm_test_flash); memcpy(&jm_test_flash,buf,len);
  }
  return write_ok; }

static void check_frame(int expected) {
  for (int i=0;i<sweep_points;++i)
    assert(measured[0][i][0]==expected && measured[0][i][1]==-expected);
}
int main(void) {
  test_bat_mv=4060;
  assert(adc_vbat_read()==4060 && bat_reads==1);
  test_bat_mv=3980; clock_ms=1999;
  assert(adc_vbat_read()==4060 && bat_reads==1);
  clock_ms=2000;
  assert(adc_vbat_read()==4050 && bat_reads==2);
  test_bat_mv=-1; clock_ms=4000;
  assert(adc_vbat_read()==-1 && bat_reads==3);
  clock_ms=4001;
  assert(adc_vbat_read()==-1 && bat_reads==3);
  test_bat_mv=3900; clock_ms=6000;
  assert(adc_vbat_read()==3900 && bat_reads==4);
  puts("Battery sample timing, smoothing, invalid data and recovery passed");
  config.touch_ok=1;
  frequency0=14000000; frequency1=14350000;
  set_sweep_points(201);
  generation=1;
  assert(sweep(true) && jm_frame_ready());
  for (unsigned i=1;i<201;++i) {
    reads=0; interrupt_at=i; ++generation;
    assert(!sweep(true) && jm_scan.next==(int)i);
    check_frame(generation-1);
    operation_requested=0; interrupt_at=0;
    assert(sweep(true) && reads==201);
    check_frame(generation);
  }
  puts("200 interrupted/resumed sweeps kept the prior frame intact");
  reads=0; interrupt_at=55; ++generation;
  assert(!sweep(true));
  frequency0+=500;
  assert(!jm_frame_ready());
  operation_requested=0; reads=interrupt_at=0; ++generation;
  assert(sweep(true) && reads==201);
  check_frame(generation);
  failures=2; retries=0; reads=0;
  assert(sweep(true) && retries==2 && reads==203);
  failures=3; retries=0; reads=0;
  assert(sweep(true) && retries==2 && reads==204 && ack_phase==4);
  assert(sweep(false) && !jm_frame_ready());
  puts("Grid change, RF retries, acknowledgement and foreground invalidation passed");
  assert(!dt_results_write(spi_buffer) && !writes && save_error);
  erase_ok=1; save_error=NULL;
  assert(!dt_results_write(spi_buffer) && writes==1 && save_error);
  write_ok=1; save_error=NULL;
  assert(dt_results_write(spi_buffer) && writes==2 && !save_error);
  // Upgrade an R10 page, save R11 data, and simulate another boot.
  config_t legacy=config;
  legacy.magic=FV2_MAGIC; legacy._reserved[1]|=DT_FLAG_METRES;
  legacy.touch[3]=1876;
  legacy.checksum=checksum(&legacy,offsetof(config_t,checksum));
  memset(&jm_test_flash,0xff,sizeof jm_test_flash);
  jm_test_flash.original=legacy;
  config_load();
  assert(!memcmp(&config,&legacy,sizeof legacy) && !jm_saved.antenna);
  U.view=V_CHECK; U.trim_page=true; U.antenna=JM_V; U.wire_m=10.0f;
  dt_band=5; dt_target_freq=14200000;
  assert(jm_confirm());
  unsigned before=writes;
  assert(jm_confirm() && writes==before);
  assert(!config_save() && writes==before);
  U.view=V_COAXT; U.cx_um=1000000; U.cx_lstep=0;
  assert(jm_confirm());
  memset(&jm_saved,0,sizeof jm_saved); memset(&config,0,sizeof config);
  memset(&U,0,sizeof U);
  config_load(); jm_restore_preferences();
  assert(U.antenna==JM_V && U.wire_m==10.0f && jm_saved.target_hz==14200000);
  assert(jm_metric() && U.cx_len10==10 && U.cx_lstep==0 && config.touch[3]==1876);
  assert(config.checksum==checksum(&config,offsetof(config_t,checksum)));
  U.view=V_COAXT; U.cx_um=2000000; write_ok=0;
  assert(!jm_confirm() && jm_saved.coax_um==1000000 && save_error);
  write_ok=1; save_error=NULL;
  jm_test_flash.prefs.antenna=100;
  config_load(); assert(!jm_saved.antenna && config.touch[3]==1876);
  puts("R10 upgrade, R11 restart, unchanged writes, error and corruption tests passed");
  puts("Flash erase failure, write failure and success passed");
  for (int d=-1;d<=1;d+=2) {
    for(int i=0;i<JM_QUEUE_LIMIT+1;i++) jm_enqueue(&jm_queue,d);
    assert(jm_queue.steps==d*JM_QUEUE_LIMIT);
    assert(take_steps(false)==d && take_steps(true)==d*(JM_QUEUE_LIMIT-1));
    assert(!jm_queue.steps);
  }
  assert(jm_queue.overflows==2);
  JmScroll scroll={0};
  uint32_t start=UINT32_MAX-150;
  for (uint32_t t=0;t<=600;t+=10) {
    jm_turn(&scroll,start+t);
    assert(jm_defer(&scroll,start+t,true)==(t<JM_SWEEP_GRACE_MS));
  }
  assert(!jm_defer(&scroll,start+700,true) && !scroll.active);
  puts("Signed queue, overflow, continuous wheel and timer rollover passed");

  // Exercise the actual scheduler with a new turn before every iteration.
  set_sweep_points(101);
  U.active=true; U.view=V_CHART; U.chart=DT_CHART_SWR;
  last_button=0; interrupt_at=0; reads=0; ++generation;
  for (unsigned t=0;t<=1400;t+=10) {
    clock_ms=t;
    jm_turn(&jm_ui.scroll,t);
    jm_enqueue(&jm_queue,1);
    bool done=jm_acquire();
    assert(reads==(t<400 ? 0 : 1+(t-400)/10));
    assert(done==(t==1400));
    assert(take_steps(true)==1);
    operation_requested=OP_NONE;
  }
  check_frame(generation);
  // A touch discards the in-flight work, preserving only the completed trace.
  interrupt_at=reads+12;
  ++generation;
  assert(!jm_acquire() && jm_scan.next==0);
  check_frame(generation-1);
  puts("SWR scheduler finished a trace under continuous turns and discarded a touched sweep");
}
