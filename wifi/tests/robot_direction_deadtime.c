/* Real EE scheduler, mock USB only. No physical relay commands. */
#define main robot_usb_baseline_main
#include "robot_usb.c"
#undef main
int main(void){unsigned stopped,w;mock_board=SEDA_RELAY_BOARD_DCT;robot_usb_init(0);run(0,1,1,1000);U(robot.deadms==50&&robot.ready&&!mask);
 robot_poll_at=now+100000;run(ROBOT_FORWARD,1,1,200);U(mask==5);
 run(0,1,1,30);U(!mask);stopped=off_time[0];run(ROBOT_FORWARD,1,1,50);U(mask==5&&r1_on_at-stopped<50);
 run(0,1,1,30);U(!mask);stopped=off_time[0];run(ROBOT_BACK,1,1,30);U(!mask&&now-stopped<=50);run(ROBOT_BACK,1,1,40);U(mask==10&&now-stopped>=50);
 run(0,1,1,30);U(!mask);w=writes;run(ROBOT_FORWARD,1,1,10);U(!mask);run(0,1,1,300);U(!mask&&writes==w); /* no latch */
 U(!robot_web(&robot,"forward?s=100",now));run(0,1,1,200);U(mask==5);U(!robot_web(&robot,"stop?s=101",now));run(0,1,1,30);U(!mask);stopped=off_time[0];
 U(!robot_web(&robot,"forward?s=102",now));run(0,1,1,50);U(mask==5&&r1_on_at-stopped<50);U(!robot_web(&robot,"stop?s=103",now));run(0,1,1,30);U(!mask);
 U(!robot_web(&robot,"back?s=104",now));run(0,1,1,10);U(!mask);U(!robot_web(&robot,"stop?s=105",now));run(0,1,1,300);U(!mask);
 printf("ROBOT_DIRECTION_TEST PASS checks=%u same-direction-under50ms reverse-min50ms release-during-wait-never-starts pad-and-web OFF-first\n",checks);return 0;}
