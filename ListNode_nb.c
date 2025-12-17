#include "ListNode_nb.h"

#include <stdlib.h> 
#include <stdio.h>

void
destroyListNode_nb(ListNode_nb_t *this){
    free(this);
}

ListNode_nb_t*
createListNode_nb(void *payload, ListNode_nb_t *next){
    ListNode_nb_t *new_list_node = (ListNode_nb_t *)malloc(sizeof(ListNode_nb_t));
    if(new_list_node == NULL){
        fprintf(stderr, "createListNode(); malloc failed; \n");
        return NULL;
    }
    new_list_node->payload = payload;
    atomic_store(&new_list_node->next, next); // atomically store next in new_list_node->next
    new_list_node->destroyListNode = destroyListNode_nb;
    return new_list_node;
}