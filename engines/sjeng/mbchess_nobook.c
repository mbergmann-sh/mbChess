/* mbChess: replaces newbook.c (the binary opening book needs the GDBM
   library, which is not available on Windows and Android). Sjeng plays
   without its binary book; its text books (*.opn) still work, and mbChess
   plays the opening from its own book. GPL-2.0-or-later, like Sjeng. */

#include "sjeng.h"
#include "protos.h"
#include "extvars.h"

unsigned long bookpos[400], booktomove[400], bookidx; /* were in newbook.c */

void build_book (void)
{
  printf("Book building needs GDBM; not available in this build.\n");
}

move_s choose_binary_book_move (void)
{
  move_s none;
  memset(&none, 0, sizeof(none)); /* target 0: no book move */
  return none;
}

void book_learning (int result)
{
  (void)result;
}
