/* config.h for building Sjeng with qmake (mbChess), instead of the one that
   "configure" would generate. Without GDBM: the binary book (newbook.c) is
   replaced by mbchess_nobook.c, mbChess plays the opening from its own book. */
#ifndef MBCHESS_SJENG_CONFIG_H
#define MBCHESS_SJENG_CONFIG_H

#define PACKAGE "Sjeng-Free"
#define VERSION "11.2"
#define PACKAGE_NAME "Sjeng-Free"
#define PACKAGE_VERSION "11.2"
#define PACKAGE_STRING "Sjeng-Free 11.2"

#define HAVE_LIBM 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_STRSTR 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_TIMEB_H 1
#define STDC_HEADERS 1
#define RETSIGTYPE void

#ifdef _WIN32
/* Windows: ftime() for the clock, PeekNamedPipe() for input (utils.c) */
# define HAVE_FTIME 1
#else
# define HAVE_GETTIMEOFDAY 1
# define HAVE_SELECT 1
# define HAVE_SYS_TIME_H 1
# define HAVE_UNISTD_H 1
# define HAVE_STRINGS_H 1
# define HAVE_INTTYPES_H 1
# define HAVE_STDINT_H 1
# define TIME_WITH_SYS_TIME 1
#endif

#endif
