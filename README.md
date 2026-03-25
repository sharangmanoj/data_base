## Production-Grade Menu-Driven Data Structures in C

A small, product-style C project that demonstrates **menu-driven CLI UX**, **input validation**, **logging**, **automated builds**, and **tests**.

This repo currently ships an example “mini product”: **Employee DB CLI** built on a **singly linked list**.

### What you get

- **Employee Database CLI** (`build/employee_db`)
  - Add / list / find / update / delete employees
  - Persist to CSV (`data/employees.csv`)
  - Safe, repeatable menu loop + strong input validation
- **Logging framework** (`include/log.h`, `src/log/log.c`)
  - Log levels: `error`, `warn`, `info`, `debug`
  - Timestamped logs to `stderr`
- **Input framework** (`include/input.h`, `src/cli/input.c`)
  - Safe line reads, integer and double range validation, yes/no prompts
- **Data-structure practice**
  - Existing integer linked list implementation and tests under `linked_list/`
- **Automated build + test + debug + sanitizers**
  - `make employee_db`, `make test`, `make debug`, `make sanitize`

### Project layout

```text
include/                 Public headers (log, input, employee)
src/
  cli/                   CLI input helpers
  log/                   Logging implementation
  employee_db/           Mini product (employee linked list + app main)
tests/                   Unit tests for mini product
linked_list/             Your original int linked list + unit tests
data/                    Sample CSV data
build/                   Build outputs (ignored by git)
```

### Quick start

Build:

```bash
make
```

Run the Employee DB:

```bash
make run
```

Run tests:

```bash
make test
```

### CLI UX (how it behaves)

- **Menus are bounded**: every choice is validated (no undefined behavior on bad input)
- **Inputs are trimmed and validated**:
  - ID must be in range \(1..1,000,000,000\)
  - Salary must be in range \(0..1,000,000,000\)
- **Confirmation prompts** for destructive actions (delete, save-before-exit)
- **Logging** is always on (to `stderr`) and adjustable:

```bash
./build/employee_db --data data/employees.csv --log-level debug
```

### Debugging

Build a debug binary and print a ready-to-run `gdb` command:

```bash
make debug
gdb --args build/employee_db_dbg --data data/employees.csv --log-level debug
```

### Memory safety (sanitizers)

Build an AddressSanitizer + UBSan binary:

```bash
make sanitize
./build/employee_db_san --data data/employees.csv --log-level debug
```

### Extending this into more “products”

This pattern scales cleanly. Suggested next steps:

- **Student DB**: replace `Employee` with `Student` (roll number, marks, branch) + CSV persistence
- **Task manager**: use a linked list + priority queue (heap) for “due soon” views
- **Multiple DS menus**: add stack/queue/bst modules and wire them into the same UX framework

