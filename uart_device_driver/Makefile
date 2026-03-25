# UART Device Driver Makefile
# This Makefile builds the UART kernel module

# Kernel module name
MODULE_NAME := uart_driver
obj-m := $(MODULE_NAME).o

# Get kernel build directory
KDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

# Default target
all: module usertest

# Build kernel module
module:
	@echo "Building UART kernel module..."
	$(MAKE) -C $(KDIR) M=$(PWD) modules

# Build user space test application
usertest: uart_test.c
	@echo "Building UART test application..."
	gcc -Wall -Wextra -g -o uart_test uart_test.c
	@echo "Test application built: uart_test"

# Install module (requires root)
install: module
	@echo "Installing UART kernel module..."
	sudo insmod $(MODULE_NAME).ko
	@echo "UART module loaded"
	@echo "Device created at /dev/uart_dev"

# Uninstall module (requires root)
uninstall:
	@echo "Uninstalling UART kernel module..."
	sudo rmmod $(MODULE_NAME)
	@echo "UART module unloaded"

# Load module and create symlink
load: install
	@if [ -c /dev/uart_dev ]; then \
		echo "Device /dev/uart_dev ready"; \
	else \
		echo "Waiting for device..."; \
		sleep 1; \
	fi

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f uart_test
	rm -f *.o *.ko *.mod.c *.mod.o *.mod

# Check kernel module information
info:
	@echo "=== Kernel Module Info ==="
	@echo "Module Name: $(MODULE_NAME)"
	@echo "Kernel Version: $(shell uname -r)"
	@echo "Kernel Build Dir: $(KDIR)"
	@echo "Current Directory: $(PWD)"
	@echo ""
	@echo "=== Available Targets ==="
	@echo "  make           - Build module and test app"
	@echo "  make module    - Build kernel module only"
	@echo "  make usertest  - Build user test app only"
	@echo "  make install   - Load module (requires root)"
	@echo "  make uninstall - Unload module (requires root)"
	@echo "  make clean     - Remove build artifacts"
	@echo "  make test      - Run unit tests"
	@echo "  make info      - Show this info"

# Run tests
test: usertest
	@echo "=== Running UART Device Driver Tests ==="
	@if lsmod | grep -q uart_driver; then \
		./uart_test; \
	else \
		echo "Error: UART module not loaded. Run 'make install' first."; \
		exit 1; \
	fi

# Rebuild everything
rebuild: clean all

# Show device status
status:
	@echo "=== UART Device Status ==="
	@echo "Module loaded:" 
	@lsmod | grep uart_driver || echo "  Not loaded"
	@echo ""
	@echo "Device files:"
	@ls -la /dev/uart_dev 2>/dev/null || echo "  Device not found"
	@echo ""
	@echo "Kernel messages:"
	@dmesg | tail -5

# Print help
help:
	@echo "UART Device Driver Makefile"
	@echo "Usage: make [target]"
	@echo ""
	@echo "Targets:"
	@echo "  all        - Build module and test app (default)"
	@echo "  module     - Build kernel module"
	@echo "  usertest   - Build user test application"
	@echo "  install    - Load module into kernel"
	@echo "  uninstall  - Remove module from kernel"
	@echo "  load       - Install and verify"
	@echo "  clean      - Clean build artifacts"
	@echo "  rebuild    - Clean and rebuild"
	@echo "  test       - Run test suite"
	@echo "  status     - Show device status"
	@echo "  info       - Show build configuration"
	@echo "  help       - Print this message"

.PHONY: all module usertest install uninstall load clean rebuild test status info help
