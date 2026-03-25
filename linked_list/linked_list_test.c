#include "linked_list.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static void check_int(int actual, int expected, const char *msg) {
    if (actual != expected) {
        fprintf(stderr, "FAIL: %s (expected %d, got %d)\n", msg, expected, actual);
        exit(1);
    }
}

static int list_length(const Node *head) {
    int n = 0;
    while (head != NULL) {
        n++;
        head = head->next;
    }
    return n;
}

static void list_to_array(const Node *head, int *out, int out_cap) {
    int i = 0;
    while (head != NULL && i < out_cap) {
        out[i++] = head->data;
        head = head->next;
    }
}

static void check_list_values(const Node *head, const int *vals, int n, const char *msg) {
    check_int(list_length(head), n, msg);

    if (n == 0) {
        // No values to compare.
        return;
    }

    // Compare element-by-element
    int *tmp = (int*)malloc((size_t)n * sizeof(int));
    if (tmp == NULL) {
        fprintf(stderr, "FAIL: malloc failed in %s\n", msg);
        exit(1);
    }

    list_to_array(head, tmp, n);
    for (int i = 0; i < n; i++) {
        if (tmp[i] != vals[i]) {
            fprintf(stderr,
                    "FAIL: %s (at index %d: expected %d, got %d)\n",
                    msg, i, vals[i], tmp[i]);
            free(tmp);
            exit(1);
        }
    }

    free(tmp);
}

static void test_insert_end(void) {
    Node *head = NULL;
    head = insert_end(head, 10);

    check_list_values(head, (int[]){10}, 1, "insert_end on empty list");
    check_int(head->next == NULL, 1, "new tail next is NULL");

    head = insert_end(head, 20);
    head = insert_end(head, 30);
    check_list_values(head, (int[]){10, 20, 30}, 3, "insert_end preserves order");

    free_list(head);
}

static void test_delete_value(void) {
    Node *head = NULL;
    head = insert_end(head, 10);
    head = insert_end(head, 20);
    head = insert_end(head, 30);

    head = delete_value(head, 10); // delete head
    check_list_values(head, (int[]){20, 30}, 2, "delete_value deletes head");

    head = delete_value(head, 20); // delete middle (now head)
    check_list_values(head, (int[]){30}, 1, "delete_value deletes head after prior delete");

    head = delete_value(head, 30); // delete tail/head
    check_list_values(head, NULL, 0, "delete_value deletes last node");

    head = delete_value(head, 12345); // value not present
    check_list_values(head, NULL, 0, "delete_value on empty returns NULL");

    free_list(head);
}

static void test_delete_empty_and_absent(void) {
    Node *head = NULL;
    head = delete_value(head, 7);
    check_list_values(head, NULL, 0, "delete_value on empty list");
    assert(head == NULL);
}

static void test_reverse(void) {
    Node *head = NULL;
    head = reverse(head);
    check_list_values(head, NULL, 0, "reverse on empty list");

    head = insert_end(head, 1);
    head = reverse(head);
    check_list_values(head, (int[]){1}, 1, "reverse on single node");

    // Reverse multiple nodes
    free_list(head);
    head = NULL;
    head = insert_end(head, 10);
    head = insert_end(head, 20);
    head = insert_end(head, 30);
    head = reverse(head);
    check_list_values(head, (int[]){30, 20, 10}, 3, "reverse on multiple nodes");

    // Reverse back
    head = reverse(head);
    check_list_values(head, (int[]){10, 20, 30}, 3, "reverse twice restores order");

    free_list(head);
}

int main(void) {
    printf("Running linked-list tests...\n");
    test_insert_end();
    test_delete_value();
    test_delete_empty_and_absent();
    test_reverse();
    printf("All tests passed.\n");
    return 0;
}

