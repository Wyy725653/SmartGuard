#ifndef _SERIAL_H_
#define _SERIAL_H_

//GEC6818串口对应的文件名
#define GEC6818_SERIAL  0
#if GEC6818_SERIAL
#define COM2 "/dev/ttySAC1"
#define COM3 "/dev/ttySAC2"
#define COM4 "/dev/ttySAC3"
#endif

//RK3568串口对应的文件名
#define RK3568_SERIAL 1
#if RK3568_SERIAL 
#define COM0 "/dev/ttyS0"
#define COM1 "/dev/ttyS1"
#define COM3 "/dev/ttyS2"
#define COM4 "/dev/ttyS3"
#endif

extern int data[5];//需要被外部的代码所调用 需要加外部声明extern
/* 设置串口参数（初始化串口） */
void init_tty(int fd);

void gy39();

#endif
