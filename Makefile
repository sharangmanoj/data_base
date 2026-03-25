CC ?= gcc

WARN := -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes -Wmissing-prototypes -Wno-unused-parameter
STD  := -std=c11
OPT  := -O2
DBG  := -g3

INCLUDES := -Iinclude -Ilinked_list

COMMON_SRC := src/log/log.c src/cli/input.c
EMP_SRC    := src/employee_db/employee.c
EMP_APP    := src/employee_db/main.c

LL_SRC     := linked_list/linked_list.c
LL_TEST    := linked_list/linked_list_test.c

EMP_TEST   := tests/test_employee_db.c

CFLAGS := $(STD) $(WARN) $(OPT) $(DBG) $(INCLUDES) -D_POSIX_C_SOURCE=200809L
LDFLAGS :=

BUILD := build

.PHONY: all clean test run debug sanitize ll_test employee_db

all: employee_db ll_test

$(BUILD):
	mkdir -p $(BUILD)

employee_db: $(BUILD)
	$(CC) $(CFLAGS) -o $(BUILD)/employee_db $(COMMON_SRC) $(EMP_SRC) $(EMP_APP) $(LDFLAGS)

ll_test: $(BUILD)
	$(CC) $(CFLAGS) -o $(BUILD)/linked_list_test $(LL_SRC) $(LL_TEST) $(LDFLAGS)

test: $(BUILD) ll_test
	$(CC) $(CFLAGS) -o $(BUILD)/employee_db_test $(EMP_SRC) $(EMP_TEST) $(LDFLAGS)
	$(BUILD)/linked_list_test
	$(BUILD)/employee_db_test

run: employee_db
	$(BUILD)/employee_db --data data/employees.csv --log-level info

debug: $(BUILD)
	$(CC) $(STD) $(WARN) -O0 $(DBG) $(INCLUDES) -o $(BUILD)/employee_db_dbg $(COMMON_SRC) $(EMP_SRC) $(EMP_APP) $(LDFLAGS)
	@echo "Run: gdb --args $(BUILD)/employee_db_dbg --data data/employees.csv --log-level debug"

sanitize: $(BUILD)
	$(CC) $(STD) $(WARN) -O1 $(DBG) $(INCLUDES) -fsanitize=address,undefined -fno-omit-frame-pointer \
		-o $(BUILD)/employee_db_san $(COMMON_SRC) $(EMP_SRC) $(EMP_APP) $(LDFLAGS)
	@echo "Run: $(BUILD)/employee_db_san --data data/employees.csv --log-level debug"

clean:
	rm -rf $(BUILD)
