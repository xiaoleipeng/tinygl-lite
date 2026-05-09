#!/bin/bash

# Get current directory of the script
CUR_DIR=$(cd $(dirname $0); pwd)
cd ${CUR_DIR}

# Fail pipeline if any command fails
set -o pipefail

# Find all C/C++ source/header files managed by git
FILES=$(git ls-files '*.c' '*.cpp' '*.h' '*.hpp')

if [ -z "$FILES" ]; then
    echo "No C/C++ files found."
    echo "TinyGL code format check passed"
    exit 0
fi

echo "Checking formatting..."

NEEDS=()

# Use clang-format -n to check formatting
for f in $FILES; do
    if ! clang-format -n --style=file --Werror "$f"; then
        NEEDS+=("$f")
    fi
done

# If no files need formatting
if [ ${#NEEDS[@]} -eq 0 ]; then
    echo "TinyGL code format check passed"
    exit 0
fi

# Otherwise list problematic files
echo "❌ ${#NEEDS[@]} file(s) need formatting:"
printf "  - %s\n" "${NEEDS[@]}"

echo
echo "To fix formatting, run:"
echo "  clang-format -i --style=file ${NEEDS[*]}"

exit 1
