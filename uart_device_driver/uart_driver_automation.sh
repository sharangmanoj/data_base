#!/bin/bash

################################################################################
# UART Device Driver Automation Script
# 
# This script automates the build, load, test, and cleanup process for the
# UART device driver. It handles dependency checking, sudo elevation, and
# comprehensive error handling.
#
# Usage: ./uart_driver_automation.sh [command]
# Commands: build, load, test, unload, clean, rebuild, status, help
################################################################################

set -e

# Color codes
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Script configuration
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEVICE_NAME="uart_dev"
DEVICE_PATH="/dev/$DEVICE_NAME"
MODULE_NAME="uart_driver"
LOG_FILE="${SCRIPT_DIR}/uart_driver.log"

################################################################################
# Utility Functions
################################################################################

# Print colored messages
print_info() {
    echo -e "${BLUE}[INFO]${NC} $*"
}

print_success() {
    echo -e "${GREEN}[SUCCESS]${NC} $*"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $*"
}

print_warning() {
    echo -e "${YELLOW}[WARNING]${NC} $*"
}

# Log messages
log_message() {
    echo "[$(date '+%Y-%m-%d %H:%M:%S')] $*" >> "$LOG_FILE"
}

# Check if running as root
check_root() {
    if [[ $EUID -ne 0 ]]; then
        return 1
    fi
    return 0
}

# Elevate to root if needed
elevate_to_root() {
    if ! check_root; then
        print_warning "This command requires root privileges"
        exec sudo "$0" "$@"
    fi
}

# Check if command exists
command_exists() {
    command -v "$1" > /dev/null 2>&1
}

# Check dependencies
check_dependencies() {
    local missing_deps=0
    local required_cmds=("gcc" "make" "insmod" "rmmod" "modprobe")
    
    print_info "Checking dependencies..."
    
    for cmd in "${required_cmds[@]}"; do
        if command_exists "$cmd"; then
            print_success "Found: $cmd"
        else
            print_error "Missing: $cmd"
            missing_deps=1
        fi
    done
    
    if [ $missing_deps -ne 0 ]; then
        print_error "Missing required dependencies. Please install them."
        return 1
    fi
    
    return 0
}

# Check if module is already loaded
is_module_loaded() {
    lsmod | grep -q "^$MODULE_NAME"
}

# Check if device exists
device_exists() {
    [ -c "$DEVICE_PATH" ]
}

################################################################################
# Build Functions
################################################################################

build_module() {
    print_info "Building UART device driver module..."
    log_message "Starting module build"
    
    cd "$SCRIPT_DIR"
    
    if make module > "${LOG_FILE}.build" 2>&1; then
        print_success "Module build completed"
        log_message "Module build successful"
        return 0
    else
        print_error "Module build failed. Check ${LOG_FILE}.build for details"
        log_message "Module build failed"
        cat "${LOG_FILE}.build"
        return 1
    fi
}

build_usertest() {
    print_info "Building user test application..."
    log_message "Starting user test build"
    
    cd "$SCRIPT_DIR"
    
    if make usertest > "${LOG_FILE}.build" 2>&1; then
        print_success "User test application built"
        log_message "User test build successful"
        return 0
    else
        print_error "User test build failed. Check ${LOG_FILE}.build for details"
        log_message "User test build failed"
        cat "${LOG_FILE}.build"
        return 1
    fi
}

build_all() {
    print_info "Starting complete build process..."
    
    # Check dependencies first
    if ! check_dependencies; then
        return 1
    fi
    
    # Build module
    if ! build_module; then
        return 1
    fi
    
    # Build user test
    if ! build_usertest; then
        return 1
    fi
    
    print_success "Complete build finished successfully"
    log_message "Complete build successful"
    return 0
}

################################################################################
# Load/Unload Functions
################################################################################

load_module() {
    elevate_to_root "$@"
    
    print_info "Loading UART device driver module..."
    log_message "Attempting to load module"
    
    # Check if module file exists
    if [ ! -f "${SCRIPT_DIR}/${MODULE_NAME}.ko" ]; then
        print_error "Module file not found. Run 'build' first."
        return 1
    fi
    
    # Check if already loaded
    if is_module_loaded; then
        print_warning "Module is already loaded"
        return 0
    fi
    
    # Insert module
    if insmod "${SCRIPT_DIR}/${MODULE_NAME}.ko" 2>&1 | tee -a "$LOG_FILE"; then
        # Wait for device to appear
        local max_attempts=10
        local attempt=0
        
        while [ $attempt -lt $max_attempts ] && ! device_exists; do
            sleep 0.1
            ((attempt++))
        done
        
        if device_exists; then
            print_success "Module loaded and device created at $DEVICE_PATH"
            log_message "Module loaded successfully"
            
            # Fix permissions if needed
            chmod 666 "$DEVICE_PATH" 2>/dev/null || true
            
            return 0
        else
            print_error "Device file was not created"
            log_message "Device file creation failed"
            return 1
        fi
    else
        print_error "Failed to insert module"
        log_message "Module insertion failed"
        return 1
    fi
}

unload_module() {
    elevate_to_root "$@"
    
    print_info "Unloading UART device driver module..."
    log_message "Attempting to unload module"
    
    if ! is_module_loaded; then
        print_warning "Module is not currently loaded"
        return 0
    fi
    
    if rmmod "$MODULE_NAME" 2>&1 | tee -a "$LOG_FILE"; then
        print_success "Module unloaded successfully"
        log_message "Module unloaded successfully"
        return 0
    else
        print_error "Failed to unload module"
        log_message "Module unload failed"
        return 1
    fi
}

################################################################################
# Test Functions
################################################################################

run_tests() {
    print_info "Running UART device driver tests..."
    log_message "Starting test execution"
    
    # Check if module is loaded
    if ! is_module_loaded; then
        print_error "Module is not loaded. Please run 'load' first."
        return 1
    fi
    
    # Check if test binary exists
    if [ ! -x "${SCRIPT_DIR}/uart_test" ]; then
        print_error "Test binary not found. Run 'build' first."
        return 1
    fi
    
    # Run tests
    print_info "Executing test suite..."
    if "${SCRIPT_DIR}/uart_test" 2>&1 | tee -a "$LOG_FILE"; then
        print_success "All tests passed"
        log_message "Tests passed"
        return 0
    else
        print_error "Some tests failed"
        log_message "Tests failed"
        return 1
    fi
}

################################################################################
# Status Functions
################################################################################

show_status() {
    echo ""
    echo "======================================"
    echo "UART Device Driver Status"
    echo "======================================"
    
    # Module status
    echo ""
    echo "Module Status:"
    if is_module_loaded; then
        echo -e "${GREEN}✓ Loaded${NC}"
        lsmod | grep "$MODULE_NAME"
    else
        echo -e "${RED}✗ Not Loaded${NC}"
    fi
    
    # Device status
    echo ""
    echo "Device Status:"
    if device_exists; then
        echo -e "${GREEN}✓ Exists at $DEVICE_PATH${NC}"
        ls -la "$DEVICE_PATH"
    else
        echo -e "${RED}✗ Device not found${NC}"
    fi
    
    # Kernel version
    echo ""
    echo "Kernel Info:"
    uname -r
    
    # Recent log entries
    echo ""
    echo "Recent Log Entries:"
    if [ -f "$LOG_FILE" ]; then
        tail -5 "$LOG_FILE"
    else
        echo "No log file yet"
    fi
    
    echo ""
    echo "======================================"
}

################################################################################
# Cleanup Functions
################################################################################

clean() {
    print_info "Cleaning build artifacts..."
    log_message "Cleaning build artifacts"
    
    cd "$SCRIPT_DIR"
    
    if make clean > "${LOG_FILE}.clean" 2>&1; then
        print_success "Clean completed"
        log_message "Clean successful"
        return 0
    else
        print_error "Clean failed"
        log_message "Clean failed"
        return 1
    fi
}

################################################################################
# Help Functions
################################################################################

show_help() {
    cat << 'EOF'
UART Device Driver Automation Script

Usage: ./uart_driver_automation.sh [command]

Commands:
  build         Build kernel module and user test application
  load          Load module into kernel (requires root)
  test          Run test suite (module must be loaded)
  unload        Unload module from kernel (requires root)
  clean         Remove build artifacts
  rebuild       Clean and rebuild
  status        Show module and device status
  help          Show this help message

Examples:
  # Build everything
  ./uart_driver_automation.sh build
  
  # Build and load (will prompt for sudo)
  ./uart_driver_automation.sh build
  ./uart_driver_automation.sh load
  
  # Run complete workflow
  ./uart_driver_automation.sh rebuild
  ./uart_driver_automation.sh load
  ./uart_driver_automation.sh test
  
  # Cleanup
  ./uart_driver_automation.sh unload
  ./uart_driver_automation.sh clean

Features:
  ✓ Automatic dependency checking
  ✓ Automatic root elevation with sudo
  ✓ Colored output for easy reading
  ✓ Comprehensive logging to uart_driver.log
  ✓ Permission fixing for device file
  ✓ Status monitoring

Log file: ./uart_driver.log

EOF
}

################################################################################
# Main Script Logic
################################################################################

main() {
    local command="${1:-help}"
    
    # Initialize log
    log_message "Script started with command: $command"
    
    # Create log file if it doesn't exist
    if [ ! -f "$LOG_FILE" ]; then
        touch "$LOG_FILE"
    fi
    
    case "$command" in
        build)
            build_all
            ;;
        module)
            build_module
            ;;
        usertest)
            build_usertest
            ;;
        load)
            load_module
            ;;
        unload)
            unload_module
            ;;
        test|tests)
            run_tests
            ;;
        status|info)
            show_status
            ;;
        clean)
            clean
            ;;
        rebuild)
            clean && build_all
            ;;
        fulltest|full)
            build_all && load_module && run_tests
            ;;
        help|--help|-h)
            show_help
            ;;
        *)
            print_error "Unknown command: $command"
            echo ""
            show_help
            exit 1
            ;;
    esac
    
    local exit_code=$?
    log_message "Script completed with exit code: $exit_code"
    exit $exit_code
}

# Run main function
main "$@"
