#!/bin/bash
set -e

METHODS=("VNS" "TABOO_SEARCH" "GA" "GRASP" "HF" "LB")
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo "Starting parameter tuning for LOCAL_BRANCHING..."

for method in "${METHODS[@]}"; do
    echo "Launching tuning for $method in the background..."
    (cd "$SCRIPT_DIR/csv" && ../../../build/TSP --tune "$method") > "$SCRIPT_DIR/logs/${method}_tuning.log" 2>&1 &
done

echo "All 6 methods launched! Waiting for them to finish... (You can check their progress in the *_tuning.log files)"
wait

echo "========================================="
echo "All tuning runs completed successfully!"
echo "Now generating Performance Profile PDF plots..."

for method in "${METHODS[@]}"; do
    file_name="${method,,}"
    file_name="${file_name%_search}"
    # Only generate plots if the CSV files were created successfully
    if [ -f "$SCRIPT_DIR/csv/${file_name}_tune_cost.csv" ] && [ -f "$SCRIPT_DIR/csv/${file_name}_tune_time.csv" ]; then
        python3 "$SCRIPT_DIR/../perfprof3.py" -P "$method Tuning (Cost)" -X "Cost Ratio" "$SCRIPT_DIR/csv/${file_name}_tune_cost.csv" "$SCRIPT_DIR/pdf/${method}_tune_cost.pdf" --no-max-cols --maxratio -1
        python3 "$SCRIPT_DIR/../perfprof3.py" -P "$method Tuning (Time)" -X "Time Ratio" "$SCRIPT_DIR/csv/${file_name}_tune_time.csv" "$SCRIPT_DIR/pdf/${method}_tune_time.pdf" --no-max-cols 
    fi
done

echo "Tuning PDF plots generated successfully!"
