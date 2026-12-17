#!/bin/bash
# Build script for GMod-PSP

# Check for pspdev
if [ -z "$PSPDEV" ]; then
    echo "Error: PSPDEV environment variable not set"
    echo "Please source the pspdev environment or install pspdev"
    exit 1
fi

export PATH="$PSPDEV/bin:$PATH"

# Create build directory
mkdir -p build
cd build

# Configure with CMake
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build
make -j$(nproc)

echo "Build complete. EBOOT.PBP should be in build/"
