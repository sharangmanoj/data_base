// Simple singly linked list utilities for demonstration/testing.
#ifndef LINKED_LIST_H
#define LINKED_LIST_H

typedef struct Node {
    int data;
    struct Node *next;
} Node;

Node* insert_end(Node *head, int data);
Node* delete_value(Node *head, int value);
Node* reverse(Node *head);
void print_list(const Node *head);
void free_list(Node *head);

#endif // LINKED_LIST_H

