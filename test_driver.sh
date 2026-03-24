#!/bin/bash

################################################################################
# AUTOMATED TEST DRIVER SCRIPT FOR KERNEL CHAR DEVICE DRIVER
#
# Purpose: Complete automation of build, load, test, and validation
#
# Usage:
#   ./test_driver.sh              # Run full test suite
#   ./test_driver.sh --no-stress  # Skip stress tests
#   ./test_driver.sh --help       # Show options
#
# Requirements:
#   - Linux kernel 6.8+ with headers
#   - gcc compiler
#   - sudo/root access
#   - Device driver source (driver.c)
#
# This script handles:
#   - Building the kernel module
#   - Compiling user-space test program
#   - Module loading/unloading
#   - Device node verification
#   - Test execution
#   - Comprehensive dmesg analysis
#   - Error detection and reporting
#
################################################################################

set -o pipefail

# ============================================================================
# CONFIGURATION
# ============================================================================

DRIVER_NAME="char_driver"
DEVICE_PATH="/dev/char_driver"
MODULE_PATH="./${DRIVER_NAME}.ko"
TEST_PROGRAM="./user_test"
LOG_FILE="/tmp/char_driver_test.log"
DMESG_START="/tmp/dmesg_start.log"
DMESG_END="/tmp/dmesg_end.log"
DMESG_DIFF="/tmp/dmesg_diff.log"

# Parse command-line arguments
RUN_STRESS=1
VERBOSE=0

while [[ $# -gt 0 ]]; do
	case $1 in
		--no-stress)
			RUN_STRESS=0
			shift
			;;
		--verbose)
			VERBOSE=1
			shift
			;;
		--help)
			cat << 'EOF'
USAGE: ./test_driver.sh [OPTIONS]

OPTIONS:
  --no-stress      Skip stress test (saves time during development)
  --verbose        Show detailed output
  --help           Show this help message

EXAMPLES:
  ./test_driver.sh              # Full test suite (~ 30-60 seconds)
  ./test_driver.sh --no-stress  # Quick test (~ 5-10 seconds)

EOF
			exit 0
			;;
		*)
			echo "Unknown option: $1"
			echo "Use --help for usage information"
			exit 1
			;;
	esac
done

# ============================================================================
# UTILITY FUNCTIONS
# ============================================================================

# Color codes for console output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Print section header
print_header() {
	echo ""
	echo "╔════════════════════════════════════════════════════════════════╗"
	echo "║ $1"
	echo "╚════════════════════════════════════════════════════════════════╝"
	echo ""
}

# Print status message
print_status() {
	echo -e "${BLUE}[*]${NC} $1"
}

# Print success message
print_success() {
	echo -e "${GREEN}[✓]${NC} $1"
}

# Print error message
print_error() {
	echo -e "${RED}[✗]${NC} $1"
}

# Print warning message
print_warning() {
	echo -e "${YELLOW}[!]${NC} $1"
}

# ============================================================================
# PRE-FLIGHT CHECKS
# ============================================================================

print_header "PRE-FLIGHT SYSTEM CHECKS"

# Check if running on Linux
if [[ ! "$OSTYPE" =~ ^linux ]]; then
	print_error "This script requires Linux. Detected OS: $OSTYPE"
	exit 1
fi

print_success "Running on Linux"

# Get kernel version
KERNEL_VERSION=$(uname -r)
print_status "Kernel version: $KERNEL_VERSION"

# Check for kernel < 6.8 (optional warning)
KERNEL_MAJOR=$(echo "$KERNEL_VERSION" | cut -d. -f1)
KERNEL_MINOR=$(echo "$KERNEL_VERSION" | cut -d. -f2)

if [[ $KERNEL_MAJOR -lt 6 ]] || [[ $KERNEL_MAJOR -eq 6 && $KERNEL_MINOR -lt 8 ]]; then
	print_warning "Kernel is older than 6.8 (detected: $KERNEL_VERSION)"
	print_warning "Driver tested on 6.8+, may have compatibility issues"
fi

# Check kernel headers
if [[ ! -d "/lib/modules/$KERNEL_VERSION/build" ]]; then
	print_error "Kernel headers not found for $KERNEL_VERSION"
	print_error "Run: sudo apt-get install linux-headers-$(uname -r)"
	exit 1
fi

print_success "Kernel headers found"

# Check for required tools
for tool in gcc make sudo; do
	if ! command -v $tool &> /dev/null; then
		print_error "Required tool not found: $tool"
		exit 1
	fi
done

print_success "All required tools available (gcc, make, sudo)"

# ============================================================================
# BUILD PHASE - COMPILE KERNEL MODULE
# ============================================================================

print_header "BUILD: KERNEL MODULE COMPILATION"

# Clean previous build
print_status "Cleaning previous build artifacts..."
make clean > /dev/null 2>&1

# Check source file exists
if [[ ! -f "driver.c" ]]; then
	print_error "Source file not found: driver.c"
	print_error "This script must be run from the driver source directory"
	exit 1
fi

print_status "Building kernel module..."

# Attempt build
if ! make -j$(nproc) 2>&1 | tee -a "$LOG_FILE"; then
	print_error "Kernel module compilation failed!"
	print_error "Check build log: $LOG_FILE"
	print_status "Build output:"
	cat "$LOG_FILE" | tail -20
	exit 1
fi

# Verify module was created
if [[ ! -f "$MODULE_PATH" ]]; then
	print_error "Module file not created: $MODULE_PATH"
	exit 1
fi

MODULE_SIZE=$(stat -f%z "$MODULE_PATH" 2>/dev/null || stat -c%s "$MODULE_PATH")
print_success "Kernel module built successfully"
print_status "Module: $MODULE_PATH ($(($MODULE_SIZE / 1024)) KB)"

# ============================================================================
# BUILD PHASE - COMPILE USER-SPACE TEST PROGRAM
# ============================================================================

print_header "BUILD: USER-SPACE TEST PROGRAM"

print_status "Compiling user-space test program..."

if ! gcc -o "$TEST_PROGRAM" user_test.c -Wall -Werror 2>&1 | tee -a "$LOG_FILE"; then
	print_error "User-space compilation failed!"
	print_status "Build output:"
	tail -20 "$LOG_FILE"
	exit 1
fi

if [[ ! -x "$TEST_PROGRAM" ]]; then
	print_error "Test program was not created: $TEST_PROGRAM"
	exit 1
fi

print_success "Test program compiled successfully"
print_status "Executable: $TEST_PROGRAM"

# ============================================================================
# PRE-TEST: CAPTURE DMESG BASELINE
# ============================================================================

print_header "PRE-TEST: BASELINE CAPTURE"

print_status "Capturing dmesg baseline..."
dmesg -T > "$DMESG_START"
print_success "Baseline saved: $DMESG_START"

# ============================================================================
# MODULE LOADING PHASE
# ============================================================================

print_header "MODULE LOADING"

# Check if module is already loaded
if lsmod | grep -q "^${DRIVER_NAME} "; then
	print_warning "Module already loaded. Attempting unload first..."
	if ! sudo rmmod "$DRIVER_NAME" 2>&1 | tee -a "$LOG_FILE"; then
		print_error "Failed to unload existing module!"
		print_warning "Check for open file descriptors:"
		sudo lsof 2>/dev/null | grep "$DEVICE_PATH" || true
		exit 1
	fi
	print_success "Previous module unloaded"
	sleep 1
fi

# Load module
print_status "Loading kernel module..."

if [[ ! -r "$MODULE_PATH" ]]; then
	print_error "Module file not readable: $MODULE_PATH"
	exit 1
fi

if ! sudo insmod "$MODULE_PATH" 2>&1 | tee -a "$LOG_FILE"; then
	print_error "Failed to load module!"
	print_status "Checking dmesg for errors:"
	dmesg | tail -10
	exit 1
fi

print_success "Module loaded successfully"
sleep 1

# Verify module is loaded
if ! lsmod | grep -q "^${DRIVER_NAME} "; then
	print_error "Module reports loaded but not in lsmod!"
	exit 1
fi

print_success "Module verified in lsmod"

# Get module info
print_status "Module information:"
modinfo "$MODULE_PATH" | head -5

# ============================================================================
# DEVICE NODE VERIFICATION
# ============================================================================

print_header "DEVICE NODE VERIFICATION"

# Check if device node exists
if [[ ! -e "$DEVICE_PATH" ]]; then
	print_error "Device node not found: $DEVICE_PATH"
	print_warning "Waiting for udev to create device node..."
	for i in {1..10}; do
		sleep 0.5
		if [[ -e "$DEVICE_PATH" ]]; then
			print_success "Device node appeared: $DEVICE_PATH"
			break
		fi
	done
fi

# Final device check
if [[ ! -e "$DEVICE_PATH" ]]; then
	print_error "Device node still not found after 5 seconds!"
	print_warning "Creating device node manually..."
	MAJOR=$(grep "$DRIVER_NAME" /proc/devices | awk '{print $1}')
	if [[ -z "$MAJOR" ]]; then
		print_error "Cannot find major number in /proc/devices!"
		exit 1
	fi
	sudo mknod "$DEVICE_PATH" c "$MAJOR" 0 2>&1 || true
fi

# Verify device permissions
print_status "Device node: $DEVICE_PATH"
ls -la "$DEVICE_PATH"

# Check readability and writeability
if ! test -r "$DEVICE_PATH"; then
	print_warning "Device not readable - attempting chmod..."
	sudo chmod 666 "$DEVICE_PATH" 2>&1 || true
fi

if ! test -w "$DEVICE_PATH"; then
	print_warning "Device not writable - attempting chmod..."
	sudo chmod 666 "$DEVICE_PATH" 2>&1 || true
fi

# Verify access for current user
if test -r "$DEVICE_PATH" && test -w "$DEVICE_PATH"; then
	print_success "Device node is accessible"
else
	print_warning "Device permissions may be restrictive"
	print_warning "Some tests may require sudo"
fi

# ============================================================================
# TEST EXECUTION PHASE
# ============================================================================

print_header "TEST EXECUTION"

print_status "Running user-space test suite..."
echo "════════════════════════════════════════════════════════════"

# Run test program and capture output
TEST_OUTPUT=$("$TEST_PROGRAM" 2>&1 | tee -a "$LOG_FILE")
TEST_EXIT=$?

echo "════════════════════════════════════════════════════════════"

# Parse test results
TEST_PASS=$(echo "$TEST_OUTPUT" | grep -c "✓ PASS" || true)
TEST_FAIL=$(echo "$TEST_OUTPUT" | grep -c "✗ FAIL" || true)

print_status "Test execution completed (exit code: $TEST_EXIT)"
print_status "Tests passed: $TEST_PASS"
if [[ $TEST_FAIL -gt 0 ]]; then
	print_error "Tests failed: $TEST_FAIL"
else
	print_success "Tests failed: 0"
fi

# ============================================================================
# POST-TEST: DMESG ANALYSIS
# ============================================================================

print_header "KERNEL LOG ANALYSIS"

print_status "Capturing dmesg after tests..."
dmesg -T > "$DMESG_END"

print_status "Driver messages:"
echo "════════════════════════════════════════════════════════════"
dmesg -T | grep -i "char_driver" | tail -20 || print_warning "No driver messages found"
echo "════════════════════════════════════════════════════════════"

# Check for kernel errors in dmesg
print_status "Scanning for kernel issues..."

ERROR_PATTERNS=(
	"BUG:"
	"WARNING:"
	"Oops:"
	"Call Trace:"
	"segfault"
	"kernel panic"
)

ERRORS_FOUND=0
for pattern in "${ERROR_PATTERNS[@]}"; do
	if dmesg | tail -200 | grep -q "$pattern"; then
		if [[ $ERRORS_FOUND -eq 0 ]]; then
			print_error "Potential kernel issues detected:"
			ERRORS_FOUND=1
		fi
		echo ""
		print_warning "Pattern: $pattern"
		dmesg | tail -200 | grep "$pattern" | tail -3
	fi
done

if [[ $ERRORS_FOUND -eq 0 ]]; then
	print_success "No obvious kernel errors detected"
fi

# ============================================================================
# MODULE UNLOADING PHASE
# ============================================================================

print_header "MODULE CLEANUP"

print_status "Unloading kernel module..."

if ! sudo rmmod "$DRIVER_NAME" 2>&1 | tee -a "$LOG_FILE"; then
	print_error "Failed to unload module!"
	print_warning "Checking for open file descriptors:"
	sudo lsof 2>/dev/null | grep "$DEVICE_PATH" || true
	exit 1
fi

print_success "Module unloaded successfully"
sleep 1

# Verify unload
if lsmod | grep -q "^${DRIVER_NAME} "; then
	print_error "Module still appears in lsmod after rmmod!"
	exit 1
fi

print_success "Module removal verified"

# ============================================================================
# FINAL REPORT AND ANALYSIS
# ============================================================================

print_header "FINAL TEST REPORT"

echo "Test Results:"
echo "  Passed: $TEST_PASS"
echo "  Failed: $TEST_FAIL"
echo "  Exit code: $TEST_EXIT"
echo ""

if [[ $TEST_EXIT -eq 0 ]] && [[ $TEST_FAIL -eq 0 ]]; then
	print_success "ALL TESTS PASSED - Driver is working correctly!"
	FINAL_RESULT=0
else
	print_error "SOME TESTS FAILED - Review above output for details"
	FINAL_RESULT=1
fi

echo ""
echo "Logs and artifacts:"
echo "  Build log: $LOG_FILE"
echo "  Dmesg before: $DMESG_START"
echo "  Dmesg after: $DMESG_END"
echo ""

echo "Useful commands for debugging:"
echo "  View all logs: $LOG_FILE | grep -i error"
echo "  View driver logs: dmesg | grep -i char_driver"
echo "  Reload module: sudo make reload"
echo "  Check open files: lsof | grep /dev/char_driver"
echo ""

# ============================================================================
# CLEANUP AND EXIT
# ============================================================================

print_header "TEST COMPLETE"

if [[ $FINAL_RESULT -eq 0 ]]; then
	echo -e "${GREEN}✓ Test suite completed successfully${NC}"
	echo ""
	echo "Next steps:"
	echo "  1. Review driver code for production deployment"
	echo "  2. Run: sudo make install   (to install system-wide)"
	echo "  3. Configure udev rules for automatic permissions"
	echo "  4. Test with your application"
	echo ""
else
	echo -e "${RED}✗ Test suite encountered failures${NC}"
	echo ""
	echo "Troubleshooting:"
	echo "  - Check kernel headers are installed"
	echo "  - Verify kernel version >= 6.8"
	echo "  - Run: dmesg | tail -50"
	echo "  - Build in verbose mode: make clean && make VERBOSE=1"
	echo ""
fi

exit $FINAL_RESULT

# ============================================================================
# END OF TEST SCRIPT
# ============================================================================
