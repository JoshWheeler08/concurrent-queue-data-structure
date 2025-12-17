#ifndef _list_node_non_blocking_
#define _list_node_non_blocking_

#include <stdatomic.h>

typedef struct listNode_nb_t {
  void *payload;
  _Atomic(struct listNode_nb_t*) next;
  void (*destroyListNode)(struct listNode_nb_t* this);
}ListNode_nb_t;

ListNode_nb_t* createListNode_nb(void *payload, ListNode_nb_t *next);

#endif