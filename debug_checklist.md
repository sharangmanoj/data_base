# Debug Checklist for Character Device Driver

**Use this guide when troubleshooting driver issues.**

---

## Pre-Build Checklist

- [ ] Kernel version is 6.8 or later: `uname -r`
- [ ] Kernel headers are installed: `ls /lib/modules/$(uname -r)/build/`
- [ ] Build tools installed: `gcc --version && make --version`
- [ ] Running on Linux (not WSL1, not other OS): `uname -s | grep Linux`
- [ ] Working directory has `driver.c` and `Makefile`

### If Headers Missing

```bash
# Ubuntu/Debian
sudo apt-get update
sudo apt-get install linux-headers-$(uname -r) build-essential

# Fedora/RHEL
sudo yum install kernel-devel gcc make

# Check after install
ls -la /lib/modules/$(uname -r)/build
```

---

## Build Checklist

- [ ] `make clean` completed without errors
- [ ] `make` compiled successfully
- [ ] `char_driver.ko` file exists: `ls -la char_driver.ko`
- [ ] Module size reasonable: `stat -c%s char_driver.ko` (should be ~20-50 KB)
- [ ] No warnings in build output

### If Build Fails

```bash
# Get verbose output
make VERBOSE=1 clean
make VERBOSE=1

# Check compiler version
gcc --version  # Should be 4.9+ (usually much newer)

# Check kernel headers exist
ls /lib/modules/$(uname -r)/build/Makefile

# Try alternate Makefile location
KDIR=/usr/src/linux-headers-$(uname -r) make

# Full diagnostic
file char_driver.ko
modinfo char_driver.ko  # Even without loading
nm char_driver.ko | head -20
```

---

## Module Loading Checklist

- [ ] Using `sudo insmod char_driver.ko`
- [ ] Not running in privilege-restricted environment (SELinux, AppArmor)
- [ ] Module not already loaded: `lsmod | grep char_driver`
- [ ] Module loads without hanging (timeout after 10 seconds)

### If Loading Fails

**Symptom:** `insmod: ERROR: could not insert module char_driver.ko: ...`

```bash
# Step 1: Check exact error
sudo dmesg | tail -20

# Step 2: Common errors and solutions

# "Function not found" or "Unknown symbol"
# → Kernel API changed in this kernel version
# → Check kernel version in dmesg
# → May need to update driver for kernel version

# "Operation not permitted"
# → SELinux blocking? 
sudo getenforce
# → Try with admin: sudo -i then insmod

# "Cannot open "/lib/modules/.../build/Makefile"
# → Kernel headers incomplete
# → Reinstall: sudo apt-get install --reinstall linux-headers-$(uname -r)

# Step 3: Validate module before loading
modinfo ./char_driver.ko

# Step 4: Try manual insmod with verbose
sudo insmod ./char_driver.ko debug=1 2>&1

# Step 5: Check system logs
journalctl -u systemd-modules-load.service -n 50

# Step 6: Check if module is corrupt
file ./char_driver.ko
```

**If Module Hangs on Load:**

```bash
# Kill stuck process in another terminal
sudo killall -9 insmod

# Check system dmesg
dmesg | tail -50

# Try newer kernel
uname -r  # If < 6.8, upgrade kernel first
```

---

## Device Node Checklist

- [ ] Device node exists: `ls -la /dev/char_driver`
- [ ] Device is readable: `test -r /dev/char_driver && echo OK`
- [ ] Device is writable: `test -w /dev/char_driver && echo OK`
- [ ] Major number in `/proc/devices`: `grep char_driver /proc/devices`
- [ ] Device in `/sys/class`: `ls -la /sys/class/char_driver_class/`

### If Device Node Missing

```bash
# Step 1: Verify module is loaded
lsmod | grep char_driver

# Step 2: Check major number assigned
cat /proc/devices | grep char_driver

# Step 3: Wait for udev to create it (up to 5 seconds)
for i in {1..10}; do 
  sleep 0.5
  [ -e /dev/char_driver ] && break
done

# Step 4: Manually create device node
MAJOR=$(grep char_driver /proc/devices | awk '{print $1}')
if [ ! -z "$MAJOR" ]; then
  sudo mknod /dev/char_driver c $MAJOR 0
  sudo chmod 666 /dev/char_driver
  echo "Created /dev/char_driver"
fi

# Step 5: Check udev logs
sudo journalctl -u "systemd-udevd*" -n 20

# Step 6: Verify sysfs entry
ls -la /sys/class/*/char_driver_class/
```

**If Major Number Not Found:**

→ Module is not loaded properly. Check "Module Loading Checklist" above.

### Permission Issues

```bash
# Fix permissions
sudo chmod 666 /dev/char_driver

# Or run tests with sudo
sudo ./user_test

# Create persistent permissions in udev
sudo tee /etc/udev/rules.d/99-char_driver.rules << 'EOF'
KERNEL=="char_driver", MODE="0666"
EOF
sudo udevadm control --reload-rules
sudo udevadm trigger
```

---

## Test Execution Checklist

- [ ] User test program compiled: `gcc -o user_test user_test.c`
- [ ] Device node writable by current user
- [ ] No other processes using the device
- [ ] Running `./user_test` produces output
- [ ] Tests complete without hanging

### If Tests Hang

```bash
# In another terminal, check if process is stuck
ps aux | grep user_test

# Check if device is hung
ls -la /dev/char_driver

# Try reading from device with timeout
timeout 5 cat /dev/char_driver && echo OK || echo FAILED

# If stuck, kill test process
pkill -9 user_test

# Try unloading and reloading module
sudo rmmod char_driver
sleep 1
sudo insmod char_driver.ko
```

### If Tests Fail

```bash
# Re-run with verbose output
./user_test 2>&1 | tee test_output.log

# Check which specific test fails
grep "FAIL" test_output.log

# Get detailed error info
grep -A2 "FAIL" test_output.log

# Check kernel logs
dmesg | grep -i char_driver | tail -20

# Try individual operations manually
# Single open/close
echo "#!/bin/bash
exec 3< /dev/char_driver
exec 3>&-
echo OK" > /tmp/test.sh
bash /tmp/test.sh

# Single write
echo "test" > /dev/char_driver && echo OK

# Single read
head -c 100 /dev/char_driver && echo OK
```

---

## Kernel Log Analysis

### Filter for Driver Messages

```bash
# All driver messages
dmesg | grep -i char_driver

# By severity
dmesg | grep -i "char_driver.*error"
dmesg | grep -i "char_driver.*warn"
dmesg | grep -i "char_driver.*info"

# Recent messages with timestamps
dmesg -T | tail -50

# Follow in real-time (if `dmesg -f` supported)
dmesg -f -l info,warn,err | grep -i char_driver

# Or using journalctl (modern systems)
journalctl -f -p info -g "char_driver"
```

### Check for Kernel Errors

```bash
# Scan for BUG, OOPS, Warnings
dmesg | tail -100 | grep -iE "BUG|OOPS|WARNING|Call Trace|Segmentation"

# Check memory for leaks (if driver has been loaded/unloaded repeatedly)
cat /proc/meminfo

# Check for hung tasks
dmesg | tail -50 | grep -i "hung"
```

### Capture Dmesg Before/After

```bash
# Baseline before load
dmesg > /tmp/dmesg_before.txt

# Load module and run tests
sudo insmod char_driver.ko
./user_test

# After tests
dmesg > /tmp/dmesg_after.txt

# Show only new messages
diff /tmp/dmesg_before.txt /tmp/dmesg_after.txt | grep "^>"
```

---

## Module Unload Checklist

- [ ] Device handle is closed: `lsof | grep /dev/char_driver` (should be empty)
- [ ] No hung processes
- [ ] Running `sudo rmmod char_driver`
- [ ] Module no longer in `lsmod`

### If Unload Fails

**Error:** `ERROR: Module char_driver is in use`

```bash
# Step 1: Find who is using it
sudo lsof | grep /dev/char_driver
sudo lsof | grep "char_driver" # search broader

# Step 2: Kill offending processes
sudo pkill -f user_test
sudo pkill -f "test_program_name"

# Step 3: Wait for processes to release fd
sleep 2

# Step 4: Try unload again
sudo rmmod char_driver

# Step 5: Force unload if stuck (dangerous!)
sudo rmmod -f char_driver  # Only if necessary
```

### After Unload Verification

```bash
# Verify not in lsmod
lsmod | grep char_driver  # Should have no output

# Verify device node gone
ls /dev/char_driver  # Should give "No such file"

# Verify class removed
ls /sys/class/char_driver_class/  # Should give "No such file"

# Check cleanup in dmesg
dmesg | grep "char_driver" | tail -5
```

---

## Stress Test Troubleshooting

### Random Failures in Stress Test

**Normal:** First few iterations may fail while kernel memory caches warm up.  
**Abnormal:** Consistent failures after iteration 50+.

```bash
# Reduce iterations for debugging
# Edit user_test.c: change "iterations = 1000" to "= 100"

# Check system resources
free -h  # Available memory
uptime   # System load

# Kill background processes
ps aux | grep -i "X\|chrome\|firefox"
# If heavily loaded, close applications

# Run test with strace to see syscalls
strace -e trace=read,write,ioctl ./user_test 2>&1 | tail -50

# Run test with perf (if available)
perf stat ./user_test
```

### Concurrent Access Issues

If multiple processes fail:

```bash
# Test single process access first
./user_test

# Then test two processes
./user_test & 
./user_test &
wait

# Check for race conditions in dmesg
dmesg | grep -i "race\|deadlock\|mutex"

# Look for lock contention
dmesg | grep -i "sleeping" | tail -5
```

---

## Architecture-Specific Issues

### If Running on x86

```bash
# Verify x86 (32-bit or 64-bit)
uname -m          # x86_64 or i686

# Check if running 32-bit:
file /bin/bash    # Shows "ELF 64-bit" or "ELF 32-bit"

# If on 32-bit, compile for 32-bit
gcc -m32 -o user_test user_test.c
```

### If Running on ARM (Raspberry Pi, etc.)

```bash
uname -m  # Should be "armv7l", "aarch64", etc.

# ARM driver should work same way
# Just ensure kernel headers match architecture
ls -la /lib/modules/$(uname -r)/build
```

---

## Automated Diagnostics

Create this script to run all diagnostics at once:

```bash
#!/bin/bash
echo "=== System Info ==="
uname -a

echo -e "\n=== Kernel Version ==="
uname -r

echo -e "\n=== Kernel Headers ==="
ls -la /lib/modules/$(uname -r)/build/Makefile 2>/dev/null || echo "NOT FOUND"

echo -e "\n=== Module Status ==="
lsmod | grep char_driver || echo "Not loaded"

echo -e "\n=== Device Node ==="
ls -la /dev/char_driver 2>/dev/null || echo "Not found"

echo -e "\n=== Device Major Number ==="
grep char_driver /proc/devices || echo "Not registered"

echo -e "\n=== Recent Kernel Logs ==="
dmesg | grep -i char_driver | tail -10 || echo "No messages"

echo -e "\n=== System Resources ==="
free -h | head -2
ps aux | wc -l

echo -e "\nDiagnostics complete."
```

Save as `diagnose.sh`, make executable, and run:

```bash
chmod +x diagnose.sh
./diagnose.sh > /tmp/diagnostics.txt
cat /tmp/diagnostics.txt
```

---

## Performance Debugging

If driver is slow:

```bash
# Check system load
watch -n 1 'ps aux | head -20'

# Monitor kernel time vs user time
time ./user_test

# Profile driver with perf (if installed)
sudo perf record ./user_test
sudo perf report

# Check scheduler delays
dmesg | grep -i "sched\|switch"

# Monitor memory usage
watch -n 1 'free -h && echo --- && vmstat 1 2 | tail -2'
```

---

## Working Towards Resolution

**If problem persists after these checks:**

1. **Save diagnostic output:**
   ```bash
   ./diagnose.sh > diagnostics.txt
   dmesg > kernel.log
   ./test_driver.sh 2>&1 | tee test_run.log
   ```

2. **Document:**
   - Kernel version: `uname -r`
   - Error message (exact text)
   - When it occurs (build/load/test/unload)
   - What step you're on

3. **Compare with reference:**
   - Install fresh kernel 6.8+
   - Re-test on clean system
   - May reveal environmental issues

4. **Review code sections:**
   - Search `driver.c` for error comments
   - Check module_init() cleanup path
   - Verify file_operations structure correct

---

## Quick Reference Commands

```bash
# Build
make clean && make

# Load
sudo insmod char_driver.ko

# Test
./user_test

# Logs
dmesg | grep char_driver -20

# Unload
sudo rmmod char_driver

# Full cycle
make clean && make && sudo insmod char_driver.ko && ./user_test && sudo rmmod char_driver
```

---

**Last Updated:** 2026-03-24  
**Applicable to:** Linux 6.8+

