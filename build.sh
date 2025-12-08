#!/bin/bash
#
# Copyright (C) 2024 Embedded Property System
# Build script for the embedded property system
#

set -e

# Default configuration
TOPDIR="$(pwd)"
BUILD_TYPE="Release"
BUILD_DIR="build"
INSTALL_PREFIX="/usr/local"
BUILD_TESTS="OFF"
BUILD_EXAMPLES="ON"
VERBOSE="OFF"
# Where to collect built executables after build (default: ./install)
ARTIFACT_DIR="install"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Print colored output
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

# Usage information
usage() {
    cat << EOF
Usage: $0 [options]

Build the embedded property system.

Options:
    -t, --type TYPE         Build type: Debug, Release, RelWithDebInfo (default: Release)
    -d, --dir DIR          Build directory (default: build)
    -p, --prefix PREFIX    Install prefix (default: /usr/local)
    --tests                Enable building tests
    --no-examples          Disable building examples
    --artifact-dir DIR     Directory to copy executables after build (default: install)
    -j, --jobs N           Number of parallel build jobs (default: auto-detect)
    -v, --verbose          Verbose build output
    -c, --clean            Clean build directory before building
    -i, --install          Install after building
    -h, --help             Show this help message

Examples:
    $0                          # Basic release build
    $0 --type Debug --tests     # Debug build with tests
    $0 --clean --install        # Clean, build, and install
    $0 -j 4 --verbose          # Build with 4 jobs, verbose output
EOF
}

# Parse command line arguments
while [[ $# -gt 0 ]]; do
    case $1 in
        -t|--type)
            BUILD_TYPE="$2"
            shift 2
            ;;
        -d|--dir)
            BUILD_DIR="$2"
            shift 2
            ;;
        -p|--prefix)
            INSTALL_PREFIX="$2"
            shift 2
            ;;
        --artifact-dir)
            ARTIFACT_DIR="$2"
            shift 2
            ;;
        --tests)
            BUILD_TESTS="ON"
            shift
            ;;
        --no-examples)
            BUILD_EXAMPLES="OFF"
            shift
            ;;
        -j|--jobs)
            JOBS="$2"
            shift 2
            ;;
        -v|--verbose)
            VERBOSE="ON"
            shift
            ;;
        -c|--clean)
            CLEAN="1"
            shift
            ;;
        -i|--install)
            INSTALL="1"
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            print_error "Unknown option: $1"
            usage
            exit 1
            ;;
    esac
done

# Normalize paths to absolute
if [[ "$ARTIFACT_DIR" != /* ]]; then
    ARTIFACT_DIR="$TOPDIR/$ARTIFACT_DIR"
fi
if [[ "$BUILD_DIR" != /* ]]; then
    BUILD_DIR="$TOPDIR/$BUILD_DIR"
fi

# Validate build type
if [[ ! "$BUILD_TYPE" =~ ^(Debug|Release|RelWithDebInfo|MinSizeRel)$ ]]; then
    print_error "Invalid build type: $BUILD_TYPE"
    print_info "Valid types: Debug, Release, RelWithDebInfo, MinSizeRel"
    exit 1
fi

# Auto-detect number of CPU cores if not specified
if [[ -z "$JOBS" ]]; then
    if command -v nproc >/dev/null 2>&1; then
        JOBS=$(nproc)
    elif [[ -f /proc/cpuinfo ]]; then
        JOBS=$(grep -c ^processor /proc/cpuinfo)
    else
        JOBS=1
    fi
fi

print_info "Build configuration:"
echo "  Build type: $BUILD_TYPE"
echo "  Build directory: $BUILD_DIR"
echo "  Install prefix: $INSTALL_PREFIX"
echo "  Artifact directory: $ARTIFACT_DIR"
echo "  Build tests: $BUILD_TESTS"
echo "  Build examples: $BUILD_EXAMPLES"
echo "  Parallel jobs: $JOBS"
echo "  Verbose: $VERBOSE"
echo

# Check for required tools
print_info "Checking build dependencies..."

if ! command -v cmake >/dev/null 2>&1; then
    print_error "CMake is required but not installed"
    exit 1
fi

if ! command -v make >/dev/null 2>&1; then
    print_error "Make is required but not installed"
    exit 1
fi

CMAKE_VERSION=$(cmake --version | head -n1 | cut -d' ' -f3)
print_info "Found CMake version: $CMAKE_VERSION"

# Check for C compiler
if command -v gcc >/dev/null 2>&1; then
    GCC_VERSION=$(gcc --version | head -n1)
    print_info "Found GCC: $GCC_VERSION"
elif command -v clang >/dev/null 2>&1; then
    CLANG_VERSION=$(clang --version | head -n1)
    print_info "Found Clang: $CLANG_VERSION"
else
    print_error "No C compiler found (gcc or clang required)"
    exit 1
fi

# Clean build directory if requested
if [[ "$CLEAN" == "1" ]]; then
    print_info "Cleaning build directory..."
    rm -rf "$BUILD_DIR"
fi

# Create build directory
print_info "Creating build directory: $BUILD_DIR"
mkdir -p "$BUILD_DIR"

# Configure with CMake
print_info "Configuring with CMake..."
cd "$BUILD_DIR"

CMAKE_ARGS=(
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE"
    -DCMAKE_INSTALL_PREFIX="$INSTALL_PREFIX"
    -DBUILD_TESTING="$BUILD_TESTS"
    -DBUILD_EXAMPLES="$BUILD_EXAMPLES"
)

if [[ "$VERBOSE" == "ON" ]]; then
    CMAKE_ARGS+=(-DCMAKE_VERBOSE_MAKEFILE=ON)
fi

cmake "${CMAKE_ARGS[@]}" "$TOPDIR"

if [[ $? -ne 0 ]]; then
    print_error "CMake configuration failed"
    exit 1
fi

print_success "CMake configuration completed"

# Build
print_info "Building with $JOBS parallel jobs..."

MAKE_ARGS=(-j "$JOBS")
if [[ "$VERBOSE" == "ON" ]]; then
    MAKE_ARGS+=(VERBOSE=1)
fi

make "${MAKE_ARGS[@]}"

if [[ $? -ne 0 ]]; then
    print_error "Build failed"
    exit 1
fi

print_success "Build completed successfully"

# Copy executables to artifact directory for convenience
print_info "Copying executables to $ARTIFACT_DIR..."
rm -rf "$ARTIFACT_DIR"
mkdir -p "$ARTIFACT_DIR"

copy_if_exists() {
    local src="$1"
    if [[ -f "$src" ]]; then
        cp -f "$src" "$ARTIFACT_DIR"/
    fi
}

# Core tools and service
copy_if_exists "$BUILD_DIR/property_service"
copy_if_exists "$BUILD_DIR/getprop"
copy_if_exists "$BUILD_DIR/setprop"
copy_if_exists "$BUILD_DIR/proplist"
# In CMake subdir layout
copy_if_exists "$BUILD_DIR/tools/getprop"
copy_if_exists "$BUILD_DIR/tools/setprop"
copy_if_exists "$BUILD_DIR/tools/proplist"

# Examples (optional)
copy_if_exists "$BUILD_DIR/examples/basic_example"
copy_if_exists "$BUILD_DIR/examples/service_example"
copy_if_exists "$BUILD_DIR/examples/watcher_example"
copy_if_exists "$BUILD_DIR/examples/service_example_simple"

# Tests (when built)
copy_if_exists "$BUILD_DIR/tests/test_perf_1000"
copy_if_exists "$BUILD_DIR/tests/test_basic"
copy_if_exists "$BUILD_DIR/tests/test_prop_area"
copy_if_exists "$BUILD_DIR/tests/test_concurrency"
copy_if_exists "$BUILD_DIR/tests/test_service"

print_success "Artifacts copied to $ARTIFACT_DIR"

# Run tests if enabled
if [[ "$BUILD_TESTS" == "ON" ]]; then
    print_info "Running tests..."
    ctest --output-on-failure
    
    if [[ $? -ne 0 ]]; then
        print_warning "Some tests failed"
    else
        print_success "All tests passed"
    fi
fi

# Install if requested
if [[ "$INSTALL" == "1" ]]; then
    print_info "Installing to $INSTALL_PREFIX..."
    
    if [[ "$INSTALL_PREFIX" == "/usr/local" ]] || [[ "$INSTALL_PREFIX" =~ ^/usr ]]; then
        if [[ $EUID -ne 0 ]]; then
            print_warning "Installing to system directory, you may need sudo"
            sudo make install
        else
            make install
        fi
    else
        make install
    fi
    
    if [[ $? -ne 0 ]]; then
        print_error "Installation failed"
        exit 1
    fi
    
    print_success "Installation completed"
fi

# Summary
echo
print_success "Build process completed!"
echo "Build artifacts are in: $BUILD_DIR"

if [[ "$BUILD_EXAMPLES" == "ON" ]]; then
    echo
    print_info "To run examples:"
    echo "  cd $BUILD_DIR/examples"
    echo "  ./basic_example"
    echo "  ./service_example"
    echo "  ./watcher_example"
fi

if [[ "$BUILD_TESTS" == "ON" ]]; then
    echo
    print_info "To run tests:"
    echo "  cd $BUILD_DIR"
    echo "  ctest"
fi

echo
print_info "To use the command-line tools:"
echo "  $BUILD_DIR/getprop <property_name>"
echo "  $BUILD_DIR/setprop <property_name> <value>"
echo "  $BUILD_DIR/proplist"
echo "  $BUILD_DIR/property_service  # Run the property service daemon"