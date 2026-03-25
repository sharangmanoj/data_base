#ifndef EMPLOYEE_H
#define EMPLOYEE_H

#include <stddef.h>

typedef struct Employee {
    int id;
    char name[64];
    char dept[32];
    double salary;
} Employee;

typedef struct EmployeeNode {
    Employee emp;
    struct EmployeeNode *next;
} EmployeeNode;

// CRUD
int employee_list_add(EmployeeNode **head, const Employee *emp); // 1=added, 0=duplicate/err
Employee* employee_list_find(EmployeeNode *head, int id);
int employee_list_delete(EmployeeNode **head, int id); // 1=deleted
void employee_list_free(EmployeeNode *head);
size_t employee_list_count(const EmployeeNode *head);

// Display
void employee_list_print_table(const EmployeeNode *head);

// Persistence (simple CSV, header optional)
int employee_list_load_csv(EmployeeNode **head, const char *path); // returns loaded count, -1 on error
int employee_list_save_csv(const EmployeeNode *head, const char *path); // 1=ok

#endif
