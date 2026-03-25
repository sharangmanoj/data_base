#include "employee.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_duplicate_id(const EmployeeNode *head, int id) {
    while (head != NULL) {
        if (head->emp.id == id) return 1;
        head = head->next;
    }
    return 0;
}

size_t employee_list_count(const EmployeeNode *head) {
    size_t n = 0;
    while (head != NULL) {
        n++;
        head = head->next;
    }
    return n;
}

int employee_list_add(EmployeeNode **head, const Employee *emp) {
    if (head == NULL || emp == NULL) return 0;
    if (emp->id <= 0) return 0;
    if (is_duplicate_id(*head, emp->id)) return 0;

    EmployeeNode *node = (EmployeeNode*)malloc(sizeof(*node));
    if (node == NULL) return 0;
    node->emp = *emp;
    node->next = NULL;

    if (*head == NULL) {
        *head = node;
        return 1;
    }
    EmployeeNode *cur = *head;
    while (cur->next != NULL) cur = cur->next;
    cur->next = node;
    return 1;
}

Employee* employee_list_find(EmployeeNode *head, int id) {
    while (head != NULL) {
        if (head->emp.id == id) return &head->emp;
        head = head->next;
    }
    return NULL;
}

int employee_list_delete(EmployeeNode **head, int id) {
    if (head == NULL) return 0;
    EmployeeNode *cur = *head;
    EmployeeNode *prev = NULL;
    while (cur != NULL) {
        if (cur->emp.id == id) {
            if (prev == NULL) {
                *head = cur->next;
            } else {
                prev->next = cur->next;
            }
            free(cur);
            return 1;
        }
        prev = cur;
        cur = cur->next;
    }
    return 0;
}

void employee_list_free(EmployeeNode *head) {
    while (head != NULL) {
        EmployeeNode *next = head->next;
        free(head);
        head = next;
    }
}

void employee_list_print_table(const EmployeeNode *head) {
    printf("\n%-6s | %-24s | %-12s | %-10s\n", "ID", "NAME", "DEPT", "SALARY");
    printf("-------+--------------------------+--------------+-----------\n");
    if (head == NULL) {
        printf("(empty)\n\n");
        return;
    }
    while (head != NULL) {
        printf("%-6d | %-24.24s | %-12.12s | %-10.2f\n",
               head->emp.id, head->emp.name, head->emp.dept, head->emp.salary);
        head = head->next;
    }
    printf("\n");
}

static void trim(char *s) {
    if (s == NULL) return;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) { s[n - 1] = '\0'; n--; }
    size_t start = 0;
    while (s[start] && isspace((unsigned char)s[start])) start++;
    if (start > 0) memmove(s, s + start, strlen(s + start) + 1);
}

static int parse_csv_line(const char *line, Employee *out) {
    if (line == NULL || out == NULL) return 0;
    // Format: id,name,dept,salary
    char buf[512];
    strncpy(buf, line, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';

    char *save = NULL;
    char *id_s = strtok_r(buf, ",", &save);
    char *name = strtok_r(NULL, ",", &save);
    char *dept = strtok_r(NULL, ",", &save);
    char *sal_s = strtok_r(NULL, ",", &save);
    if (id_s == NULL || name == NULL || dept == NULL || sal_s == NULL) return 0;

    trim(id_s); trim(name); trim(dept); trim(sal_s);
    if (id_s[0] == '\0' || name[0] == '\0' || dept[0] == '\0' || sal_s[0] == '\0') return 0;

    char *end = NULL;
    long id = strtol(id_s, &end, 10);
    if (end == id_s || *end != '\0' || id <= 0 || id > 2147483647L) return 0;
    end = NULL;
    double salary = strtod(sal_s, &end);
    if (end == sal_s || *end != '\0' || salary < 0.0) return 0;

    out->id = (int)id;
    strncpy(out->name, name, sizeof(out->name) - 1);
    out->name[sizeof(out->name) - 1] = '\0';
    strncpy(out->dept, dept, sizeof(out->dept) - 1);
    out->dept[sizeof(out->dept) - 1] = '\0';
    out->salary = salary;
    return 1;
}

int employee_list_load_csv(EmployeeNode **head, const char *path) {
    if (head == NULL || path == NULL) return -1;
    FILE *f = fopen(path, "r");
    if (f == NULL) return -1;

    char line[512];
    int loaded = 0;
    while (fgets(line, sizeof(line), f) != NULL) {
        // strip newline
        size_t n = strlen(line);
        if (n > 0 && line[n - 1] == '\n') line[n - 1] = '\0';
        trim(line);
        if (line[0] == '\0') continue;
        if (line[0] == '#') continue;
        // allow header line "id,name,dept,salary"
        if (strncmp(line, "id,", 3) == 0) continue;

        Employee e;
        if (!parse_csv_line(line, &e)) continue;
        if (employee_list_add(head, &e)) loaded++;
    }

    fclose(f);
    return loaded;
}

int employee_list_save_csv(const EmployeeNode *head, const char *path) {
    if (path == NULL) return 0;
    FILE *f = fopen(path, "w");
    if (f == NULL) return 0;

    fputs("id,name,dept,salary\n", f);
    while (head != NULL) {
        fprintf(f, "%d,%s,%s,%.2f\n", head->emp.id, head->emp.name, head->emp.dept, head->emp.salary);
        head = head->next;
    }
    fclose(f);
    return 1;
}

