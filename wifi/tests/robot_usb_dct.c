/* EE scheduler with a USBRelay board: the Seda-specific R1 startup pulse must not run.
   gcc -std=gnu99 -Iinclude -Itests tests/robot_usb_dct.c src/robot_control.c src/robot_program.c src/wifi_files.c */
#define main robot_usb_seda_main
#include "robot_usb.c"
#undef main
int main(void){
 mock_board=SEDA_RELAY_BOARD_DCT;robot_usb_init(0);run(0,0,1,1000);
 U(binds>=2&&robot.ready&&!robot_reset&&!mask);U(robot_startup_pulse==4&&r1_ons==0);
 printf("ROBOT_USB_DCT_TEST PASS checks=%u USBRelay-ready all-OFF-synchronised no-R1-startup-pulse\n",checks);return 0;}
