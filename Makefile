CC=clang
CC-flags=-Wall -Wextra -g
LIBFLAGS = -pthread

PROGRAMS	=tests

all:	$(PROGRAMS)

.SUFFIXES:	.c .o

.c.o:;	$(CC) $(CC-flags) -c $<

C-files		=tests.c mutex_q.c ListNode.c nb_q.c ListNode_nb.c QueueSwapper.c

O-files		=$(C-files:%.c=%.o)

ListNode.c : ListNode.h

ListNode_nb.c : ListNode_nb.h

mutex_q.c : Queue.h ListNode.h

nb_q.c: Queue_nb.h ListNode_nb.h

QueueSwapper.c: QueueSwapper.h

tests.c: Queue.h Queue_nb.h myassert.h

tests: tests.o QueueSwapper.o mutex_q.o nb_q.o ListNode_nb.o ListNode.o
	$(CC) -o $@ $+ $(LIBFLAGS)

.PHONY:	clean

clean:;	rm -rf *.o $(PROGRAMS) *~