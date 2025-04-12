#!/usr/bin/env bash

set -e
set -o pipefail

TEST_DIR="./build/test"
FAILED_TESTS=()

echo "🔍 Running all tests in $TEST_DIR..."
echo "----------------------------------------"

for test_exec in "$TEST_DIR"/*/*; do
    if [[ -x "$test_exec" && ! -d "$test_exec" ]]; then
        echo "▶️  Running $(basename "$test_exec")"
        if "$test_exec"; then
            echo "✅ Passed: $(basename "$test_exec")"
        else
            echo "❌ Failed: $(basename "$test_exec")"
            FAILED_TESTS+=("$(basename "$test_exec")")
        fi
        echo "----------------------------------------"
    fi
done

echo ""
echo "🎯 Test Summary"
echo "----------------------------------------"
if [ ${#FAILED_TESTS[@]} -eq 0 ]; then
    echo "✅ All tests passed!"
else
    echo "❌ ${#FAILED_TESTS[@]} test(s) failed:"
    for name in "${FAILED_TESTS[@]}"; do
        echo " - $name"
    done
fi

