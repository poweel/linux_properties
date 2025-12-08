#!/bin/bash
#
# Copyright (C) 2024 Embedded Property System
# Cross-compilation build script for OpenWrt MIPS target
#

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

print_info() {
    echo -e "${BLUE}INFO:${NC} $1"
}

print_success() {
    echo -e "${GREEN}SUCCESS:${NC} $1"
}

print_warning() {
    echo -e "${YELLOW}WARNING:${NC} $1"
}

print_error() {
    echo -e "${RED}ERROR:${NC} $1"
}

# Cross-compilation toolchain configuration
STAGING_DIR="${STAGING_DIR:-/home/ubuntu/workspace/openwrt/op-build/staging_dir}"
TOOLCHAIN_PREFIX="${STAGING_DIR}/toolchain-mipsel_24kc_gcc-7.5.0_musl/bin/mipsel-openwrt-linux-"
TOPDIR="${TOPDIR:-$(pwd)}"

# Build configuration
BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD_DIR="${BUILD_DIR:-build-cross}"
INSTALL_PREFIX="${INSTALL_PREFIX:-${TOPDIR}/install-cross}"

# Check if staging directory exists
if [ ! -d "$STAGING_DIR" ]; then
    print_error "Staging directory not found: $STAGING_DIR"
    print_info "Please set STAGING_DIR environment variable"
    exit 1
fi

# Check if cross-compiler exists
if [ ! -f "${TOOLCHAIN_PREFIX}gcc" ]; then
    print_error "Cross-compiler not found: ${TOOLCHAIN_PREFIX}gcc"
    exit 1
fi

print_info "Cross-compilation configuration:"
echo "  Staging directory: $STAGING_DIR"
echo "  Toolchain prefix: $TOOLCHAIN_PREFIX"
echo "  Build directory: $BUILD_DIR"
echo "  Install prefix: $INSTALL_PREFIX"
echo "  Build type: $BUILD_TYPE"
echo

# Set up cross-compilation environment
export CROSS_COMPILE="$TOOLCHAIN_PREFIX"
export CC="${TOOLCHAIN_PREFIX}gcc"
export CXX="${TOOLCHAIN_PREFIX}g++"
export AR="${TOOLCHAIN_PREFIX}ar"
export STRIP="${TOOLCHAIN_PREFIX}strip"
export RANLIB="${TOOLCHAIN_PREFIX}ranlib"

# Set up CFLAGS and LDFLAGS
export CFLAGS_CPU="-I${STAGING_DIR}/target-mipsel_24kc_musl/usr/include -I${STAGING_DIR}/toolchain-mipsel_24kc_gcc-7.5.0_musl/include -I${TOPDIR}/libs/include"
export LDFLAGS_CPU="-L${STAGING_DIR}/target-mipsel_24kc_musl/usr/lib -L${STAGING_DIR}/toolchain-mipsel_24kc_gcc-7.5.0_musl/lib -L${TOPDIR}/libs"

# Combined flags
export CFLAGS="${CFLAGS_CPU} -Wall -Wextra -O2 -std=c11"
export LDFLAGS="${LDFLAGS_CPU} -lpthread"

# Verify cross-compiler
print_info "Verifying cross-compiler..."
"${CC}" --version | head -n1
if [ $? -ne 0 ]; then
    print_error "Failed to verify cross-compiler"
    exit 1
fi

# Clean build directory if requested
if [ "$1" == "clean" ]; then
    print_info "Cleaning build directory..."
    rm -rf "$BUILD_DIR"
    rm -rf "$INSTALL_PREFIX"
fi

# Create build directory
print_info "Creating build directory: $BUILD_DIR"
mkdir -p "$BUILD_DIR"
mkdir -p "$INSTALL_PREFIX"

# Build using Makefile (simpler for cross-compilation)
print_info "Building with cross-compiler..."

cd "$BUILD_DIR"

# Create a simple Makefile for cross-compilation
cat > Makefile << 'EOF'
CC ?= gcc
AR ?= ar
CFLAGS ?= -Wall -Wextra -O2 -std=c11
LDFLAGS ?= -lpthread

# Include directories
INCLUDES = -I../include -I../src

# Core library objects
CORE_OBJS = prop_area.o system_properties.o
SERVICE_OBJS = property_service.o
TOOL_OBJS = getprop.o setprop.o proplist.o
PERF_OBJS = perf_test.o
PERF_1000_OBJS = test_perf_1000.o

# Targets
all: libsystem_properties.a property_service getprop setprop proplist perf_test test_perf_1000

# Core library
libsystem_properties.a: $(CORE_OBJS)
	$(AR) rcs $@ $^

# Property service daemon
property_service: $(SERVICE_OBJS) libsystem_properties.a
	$(CC) $(LDFLAGS) -o $@ $(SERVICE_OBJS) -L. -lsystem_properties

# Tools
getprop: $(TOOL_OBJS) libsystem_properties.a
	$(CC) $(LDFLAGS) -o $@ getprop.o -L. -lsystem_properties

setprop: $(TOOL_OBJS) libsystem_properties.a
	$(CC) $(LDFLAGS) -o $@ setprop.o -L. -lsystem_properties

proplist: $(TOOL_OBJS) libsystem_properties.a
	$(CC) $(LDFLAGS) -o $@ proplist.o -L. -lsystem_properties

perf_test: $(PERF_OBJS) libsystem_properties.a
	$(CC) $(LDFLAGS) -o $@ perf_test.o -L. -lsystem_properties

test_perf_1000: $(PERF_1000_OBJS) libsystem_properties.a
	$(CC) $(LDFLAGS) -o $@ test_perf_1000.o -L. -lsystem_properties

# Compile source files
prop_area.o: ../src/prop_area.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

system_properties.o: ../src/system_properties.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

property_service.o: ../src/property_service.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

getprop.o: ../tools/getprop.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

setprop.o: ../tools/setprop.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

proplist.o: ../tools/proplist.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

perf_test.o: ../tests/perf_test.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

test_perf_1000.o: ../tests/test_perf_1000.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(CORE_OBJS) $(SERVICE_OBJS) $(TOOL_OBJS) $(PERF_OBJS) $(PERF_1000_OBJS)
	rm -f libsystem_properties.a property_service getprop setprop proplist perf_test test_perf_1000

.PHONY: all clean
EOF

# Build
make CC="$CC" AR="$AR" CFLAGS="$CFLAGS" LDFLAGS="$LDFLAGS"

if [ $? -ne 0 ]; then
    print_error "Build failed"
    exit 1
fi

print_success "Cross-compilation completed successfully"
echo
print_info "Build artifacts:"
ls -lh property_service getprop setprop proplist perf_test libsystem_properties.a 2>/dev/null || true
echo
print_info "To deploy to target board, use deploy.sh script"

# Copy executables to install-cross (flattened)
print_info "Copying executables to $INSTALL_PREFIX..."
rm -rf "$INSTALL_PREFIX"
mkdir -p "$INSTALL_PREFIX"
for f in property_service getprop setprop proplist perf_test test_perf_1000; do
	if [[ -f "$f" ]]; then
		cp -f "$f" "$INSTALL_PREFIX"/
	fi
done
print_success "Artifacts copied to $INSTALL_PREFIX"

