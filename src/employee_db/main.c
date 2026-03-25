#include "employee.h"
#include "input.h"
#include "log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_banner(const char *data_path) {
    printf("\n========================================\n");
    printf(" Employee DB (Linked List) - CLI\n");
    printf(" Data file: %s\n", data_path);
    printf("========================================\n");
}

static void print_menu(void) {
    printf("\nChoose an option:\n");
    printf("  1) Add employee\n");
    printf("  2) List employees\n");
    printf("  3) Find employee by ID\n");
    printf("  4) Update employee (dept/salary)\n");
    printf("  5) Delete employee by ID\n");
    printf("  6) Save to CSV\n");
    printf("  7) Load from CSV (merge)\n");
    printf("  0) Exit\n");
}

static void cmd_add(EmployeeNode **db) {
    Employee e = {0};
    if (!input_read_int_range("ID (1..1000000000): ", 1, 1000000000, &e.id)) return;
    if (!input_read_string("Name: ", e.name, sizeof(e.name))) return;
    if (!input_read_string("Department: ", e.dept, sizeof(e.dept))) return;
    if (!input_read_double_range("Salary (0..1000000000): ", 0.0, 1000000000.0, &e.salary)) return;

    if (!employee_list_add(db, &e)) {
        LOG_WARN("Add failed (duplicate ID or OOM). id=%d", e.id);
        printf("Could not add employee. (Duplicate ID or internal error)\n");
        return;
    }
    LOG_INFO("Added employee id=%d name=%s", e.id, e.name);
    printf("Employee added.\n");
}

static void cmd_find(EmployeeNode *db) {
    int id = 0;
    if (!input_read_int_range("Enter employee ID: ", 1, 1000000000, &id)) return;
    Employee *e = employee_list_find(db, id);
    if (e == NULL) {
        printf("Not found.\n");
        return;
    }
    printf("Found: ID=%d, Name=%s, Dept=%s, Salary=%.2f\n", e->id, e->name, e->dept, e->salary);
}

static void cmd_update(EmployeeNode *db) {
    int id = 0;
    if (!input_read_int_range("Enter employee ID: ", 1, 1000000000, &id)) return;
    Employee *e = employee_list_find(db, id);
    if (e == NULL) {
        printf("Not found.\n");
        return;
    }

    printf("Current: Name=%s, Dept=%s, Salary=%.2f\n", e->name, e->dept, e->salary);
    if (input_confirm("Update department?")) {
        char dept[32];
        if (!input_read_string("New department: ", dept, sizeof(dept))) return;
        strncpy(e->dept, dept, sizeof(e->dept) - 1);
        e->dept[sizeof(e->dept) - 1] = '\0';
    }
    if (input_confirm("Update salary?")) {
        double sal = 0;
        if (!input_read_double_range("New salary (0..1000000000): ", 0.0, 1000000000.0, &sal)) return;
        e->salary = sal;
    }
    LOG_INFO("Updated employee id=%d", id);
    printf("Employee updated.\n");
}

static void cmd_delete(EmployeeNode **db) {
    int id = 0;
    if (!input_read_int_range("Enter employee ID: ", 1, 1000000000, &id)) return;
    if (!employee_list_find(*db, id)) {
        printf("Not found.\n");
        return;
    }
    if (!input_confirm("Are you sure you want to delete?")) {
        printf("Cancelled.\n");
        return;
    }
    if (employee_list_delete(db, id)) {
        LOG_INFO("Deleted employee id=%d", id);
        printf("Deleted.\n");
    } else {
        printf("Delete failed.\n");
    }
}

static void usage(const char *argv0) {
    printf("Usage: %s [--data PATH] [--log-level error|warn|info|debug]\n", argv0);
}

int main(int argc, char **argv) {
    const char *data_path = "data/employees.csv";
    LogLevel lvl = LOG_LEVEL_INFO;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--data") == 0) {
            if (i + 1 >= argc) { usage(argv[0]); return 2; }
            data_path = argv[++i];
            continue;
        }
        if (strcmp(argv[i], "--log-level") == 0) {
            if (i + 1 >= argc) { usage(argv[0]); return 2; }
            if (!log_level_from_string(argv[++i], &lvl)) { usage(argv[0]); return 2; }
            continue;
        }
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            return 0;
        }
        usage(argv[0]);
        return 2;
    }

    log_init(lvl, stderr);

    EmployeeNode *db = NULL;
    int loaded = employee_list_load_csv(&db, data_path);
    if (loaded >= 0) LOG_INFO("Loaded %d employees from %s", loaded, data_path);
    else LOG_WARN("Could not load %s (starting empty)", data_path);

    print_banner(data_path);

    for (;;) {
        print_menu();
        int choice = -1;
        if (!input_read_int_range("Enter choice: ", 0, 7, &choice)) break;

        switch (choice) {
            case 1: cmd_add(&db); break;
            case 2: employee_list_print_table(db); break;
            case 3: cmd_find(db); break;
            case 4: cmd_update(db); break;
            case 5: cmd_delete(&db); break;
            case 6:
                if (employee_list_save_csv(db, data_path)) {
                    LOG_INFO("Saved database to %s", data_path);
                    printf("Saved.\n");
                } else {
                    LOG_ERROR("Save failed to %s", data_path);
                    printf("Save failed.\n");
                }
                break;
            case 7: {
                int n = employee_list_load_csv(&db, data_path);
                if (n >= 0) {
                    LOG_INFO("Merged %d employees from %s", n, data_path);
                    printf("Loaded %d new employees (merged).\n", n);
                } else {
                    printf("Load failed.\n");
                }
                break;
            }
            case 0:
                if (input_confirm("Save before exit?")) {
                    (void)employee_list_save_csv(db, data_path);
                }
                employee_list_free(db);
                LOG_INFO("Exit");
                return 0;
            default:
                break;
        }
    }

    employee_list_free(db);
    return 0;
}

