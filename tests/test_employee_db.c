#include "employee.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect_int(int actual, int expected, const char *msg) {
    if (actual != expected) {
        fprintf(stderr, "FAIL: %s (expected %d got %d)\n", msg, expected, actual);
        failures++;
    }
}

static void expect_str(const char *actual, const char *expected, const char *msg) {
    if (strcmp(actual, expected) != 0) {
        fprintf(stderr, "FAIL: %s (expected '%s' got '%s')\n", msg, expected, actual);
        failures++;
    }
}

static void test_add_find_delete(void) {
    EmployeeNode *db = NULL;

    Employee a = {.id = 1, .salary = 10.0};
    strncpy(a.name, "Alice", sizeof(a.name) - 1);
    strncpy(a.dept, "ENG", sizeof(a.dept) - 1);

    Employee b = {.id = 2, .salary = 20.0};
    strncpy(b.name, "Bob", sizeof(b.name) - 1);
    strncpy(b.dept, "HR", sizeof(b.dept) - 1);

    expect_int(employee_list_add(&db, &a), 1, "add alice");
    expect_int(employee_list_add(&db, &b), 1, "add bob");
    expect_int((int)employee_list_count(db), 2, "count=2");

    expect_int(employee_list_add(&db, &a), 0, "duplicate alice rejected");

    Employee *fa = employee_list_find(db, 1);
    if (fa == NULL) {
        fprintf(stderr, "FAIL: find alice returned NULL\n");
        failures++;
    } else {
        expect_str(fa->name, "Alice", "alice name");
        expect_str(fa->dept, "ENG", "alice dept");
    }

    expect_int(employee_list_delete(&db, 1), 1, "delete alice");
    expect_int(employee_list_delete(&db, 1), 0, "delete alice again");
    expect_int((int)employee_list_count(db), 1, "count=1 after delete");

    employee_list_free(db);
}

int main(void) {
    printf("Running employee-db tests...\n");
    test_add_find_delete();
    if (failures == 0) {
        printf("All tests passed.\n");
        return 0;
    }
    printf("%d test(s) failed.\n", failures);
    return 1;
}

