# ============================================================================
# PRODUCTION-GRADE KERNEL MODULE MAKEFILE
# 
# Compiles external kernel module for Linux 6.8+
# Supports both in-source and out-of-tree building
#
# Usage:
#   make                    # Build module
#   make clean              # Clean build artifacts
#   make load               # Build and load module (requires sudo)
#   make unload             # Unload module (requires sudo)
#   make reload             # Unload and reload (requires sudo)
#   make install            # Install to system modules directory
# ============================================================================

# Module name - derived from .c file
MODULE_NAME := char_driver

# Source file
SOURCE := driver.c

# Object file built by kernel build system
OBJECT := driver.o

# Module file that will be generated
MODULE := $(MODULE_NAME).ko

# ============================================================================
# KERNEL BUILD CONFIGURATION
# ============================================================================

# Detect kernel source location
# In order of preference:
# 1. KDIR environment variable (explicit override)
# 2. /lib/modules/$(uname -r)/build (standard for installed kernels)
# 3. /lib/modules/$(uname -r)/source (if build symlink doesn't exist)

KERNEL_RELEASE ?= $(shell uname -r)

# Try standard build directory first
KDIR ?= /lib/modules/$(KERNEL_RELEASE)/build

# If build directory doesn't exist, try source directory
ifeq (,$(wildcard $(KDIR)))
    KDIR := /lib/modules/$(KERNEL_RELEASE)/source
endif

# ============================================================================
# BUILD CONFIGURATION
# ============================================================================

# Additional compiler flags
# -Wall: all warnings
# -Werror: treat warnings as errors
# -Wno-declaration-after-statement: C89 vs modern C mixed declarations
CCFLAGS += -Wall -Werror

# Debug symbols (can be disabled with: make NDEBUG=1)
ifeq (,$(findstring y,$(NDEBUG)))
    CCFLAGS += -g
endif

# Optimize for size (most suitable for kernel modules)
CCFLAGS += -O2

# ============================================================================
# KBUILD INFRASTRUCTURE
# ============================================================================

# This tells the kernel build system which object files to compile
# the '$(MODULE_NAME)-objs' variable lists source files for the module
obj-m += $(MODULE_NAME).o
$(MODULE_NAME)-objs := $(OBJECT:.o=.c)

# Alternative syntax for single-file modules:
# obj-m += driver.o

# ============================================================================
# BUILD TARGETS
# ============================================================================

# Default target
all: $(MODULE)

# Build the kernel module
# This invokes the kernel's build system (kbuild)
$(MODULE): $(SOURCE)
	@echo "=========================================="
	@echo "Building module: $(MODULE_NAME)"
	@echo "Kernel release: $(KERNEL_RELEASE)"
	@echo "Kernel dir: $(KDIR)"
	@echo "=========================================="
	@if [ ! -d "$(KDIR)" ]; then \
		echo "ERROR: Kernel source directory not found: $(KDIR)"; \
		echo "Install kernel headers: sudo apt-get install linux-headers-$(KERNEL_RELEASE)"; \
		exit 1; \
	fi
	$(MAKE) -C $(KDIR) M=$(PWD) modules

# ============================================================================
# CLEANUP TARGETS
# ============================================================================

clean:
	@echo "Cleaning build artifacts..."
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f *.o *.ko *.mod.c *.mod *.order *.symvers .*.cmd .*.o

distclean: clean
	@echo "Deep clean - removing all generated files..."
	rm -f *.d

# ============================================================================
# INSTALLATION
# ============================================================================

# Install module to system modules directory
install: $(MODULE)
	@echo "Installing module to /lib/modules/$(KERNEL_RELEASE)/extra/"
	@if [ ! -d "/lib/modules/$(KERNEL_RELEASE)/extra" ]; then \
		mkdir -p /lib/modules/$(KERNEL_RELEASE)/extra; \
	fi
	install -m 644 $(MODULE) /lib/modules/$(KERNEL_RELEASE)/extra/
	depmod -a
	@echo "Module installed successfully"

# ============================================================================
# MODULE LOADING/UNLOADING (requires sudo/root)
# ============================================================================

# Load module into running kernel
load: $(MODULE)
	@echo "Loading module..."
	@if lsmod | grep -q "^$(MODULE_NAME) "; then \
		echo "WARNING: Module $(MODULE_NAME) already loaded, skipping load"; \
	else \
		sudo insmod $(PWD)/$(MODULE); \
		if [ $$? -eq 0 ]; then \
			echo "Module loaded successfully"; \
			echo "Device node: /dev/$(MODULE_NAME)"; \
			lsmod | grep $(MODULE_NAME); \
		else \
			echo "ERROR: Failed to load module"; \
			exit 1; \
		fi \
	fi

# Unload module from running kernel
unload:
	@echo "Unloading module..."
	@if lsmod | grep -q "^$(MODULE_NAME) "; then \
		sudo rmmod $(MODULE_NAME); \
		if [ $$? -eq 0 ]; then \
			echo "Module unloaded successfully"; \
		else \
			echo "ERROR: Failed to unload module"; \
			echo "Check: sudo lsof | grep /dev/$(MODULE_NAME)"; \
			exit 1; \
		fi \
	else \
		echo "Module not currently loaded"; \
	fi

# Reload: unload and load
reload: unload load
	@echo "Module reloaded"

# ============================================================================
# KERNEL-SPECIFIC BUILD INFORMATION
# ============================================================================

info:
	@echo "========== KERNEL BUILD INFORMATION ==========="
	@echo "Kernel release: $(KERNEL_RELEASE)"
	@echo "Kernel dir: $(KDIR)"
	@echo "Module name: $(MODULE_NAME)"
	@echo "Module file: $(MODULE)"
	@echo "Source file: $(SOURCE)"
	@echo "CCFLAGS: $(CCFLAGS)"
	@echo "Current directory: $(PWD)"
	@echo "=============================================="
	@uname -a
	@echo "=============================================="

# ============================================================================
# DEBUG TARGETS
# ============================================================================

# Show module information
modinfo: $(MODULE)
	@echo "============== MODULE INFORMATION ============="
	modinfo $(PWD)/$(MODULE)
	@echo "=============================================="

# Show kernel logs related to module
dmesg:
	@dmesg | tail -20
	@echo "---"
	@echo "Run: dmesg | grep -i char_driver"
	@echo "For full output: dmesg > /tmp/dmesg.log"

# ============================================================================
# HELP
# ============================================================================

help:
	@echo "========== KERNEL MODULE MAKEFILE HELP ========"
	@echo "Targets:"
	@echo "  make                  - Build module ($(MODULE))"
	@echo "  make clean            - Remove build artifacts"
	@echo "  make distclean         - Deep clean"
	@echo "  make load             - Build and load module (sudo)"
	@echo "  make unload           - Unload module (sudo)"
	@echo "  make reload           - Unload and reload (sudo)"
	@echo "  make install          - Install to /lib/modules (sudo)"
	@echo "  make info             - Show build configuration"
	@echo "  make modinfo          - Show module information"
	@echo "  make dmesg            - Show kernel logs"
	@echo ""
	@echo "Examples:"
	@echo "  make                  # Just build"
	@echo "  make load             # Build and load"
	@echo "  sudo insmod char_driver.ko   # Manual load"
	@echo "  sudo rmmod char_driver.ko    # Manual unload"
	@echo "  lsmod | grep char_driver    # Check if loaded"
	@echo "  dmesg | grep char_driver    # View driver logs"
	@echo "=============================================="

# ============================================================================
# PHONY TARGETS
# ============================================================================

# Phony targets - not actual files, always execute
.PHONY: all clean distclean load unload reload install info modinfo dmesg help

# ============================================================================
# END OF MAKEFILE
# ============================================================================
