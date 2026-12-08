/* mbChess: Android's C library (NDK) has no <sys/timeb.h>. Sjeng only needs the
   struct for its clock, which it fills with gettimeofday() (utils.c, rtime()).
   Used for Android builds only (qmake/sjeng.pro). */
#ifndef MBCHESS_SJENG_SYS_TIMEB_H
#define MBCHESS_SJENG_SYS_TIMEB_H

#include <time.h>

struct timeb {
    time_t time;
    unsigned short millitm;
    short timezone;
    short dstflag;
};

#endif
