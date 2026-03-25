#include "linked_list.h"

#include <stdio.h>
#include <stdlib.h>

Node* insert_end(Node *head, int data) {
    Node *newNode = (Node*)malloc(sizeof(Node));
    if (newNode == NULL) {
        // Keep behavior predictable: if allocation fails, don't modify the list.
        return head;
    }

    newNode->data = data;
    newNode->next = NULL; // IMPORTANT: terminate the new node

    if (head == NULL) {
        return newNode;
    }

    Node *temp = head;
    while (temp->next != NULL) {
        temp = temp->next;
    }

    temp->next = newNode;
    return head;
}

Node* delete_value(Node *head, int value) {
    if (head == NULL) {
        return NULL;
    }

    Node *temp = head;
    Node *prev = NULL;

    while (temp != NULL) {
        if (temp->data == value) {
            // Deleting head node
            if (prev == NULL) {
                head = temp->next;
            } else {
                prev->next = temp->next;
            }
            free(temp);
            return head;
        }

        prev = temp;
        temp = temp->next;
    }

    return head; // value not found
}

Node* reverse(Node *head) {
    Node *prev = NULL;
    Node *curr = head;

    while (curr != NULL) {
        Node *next = curr->next;
        curr->next = prev;
        prev = curr;
        curr = next;
    }

    return prev; // new head
}

void print_list(const Node *head) {
    while (head != NULL) {
        printf("%d -> ", head->data);
        head = head->next;
    }
    printf("NULL\n");
}

void free_list(Node *head) {
    while (head != NULL) {
        Node *next = head->next;
        free(head);
        head = next;
    }
}

