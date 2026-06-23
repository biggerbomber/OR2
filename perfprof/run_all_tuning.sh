#!/bin/bash
set -e

METHODS=("GRASP" "VNS" "GENETIC_ALGORITHM" "TABOO_SEARCH" "HARD_FIXING" "LOCAL_BRANCHING")

echo "Starting parameter tuning for all methods..."

for method in "${METHODS[@]}"; do
    echo "========================================="
    echo "Tuning $method"
    echo "========================================="
    ../build/TSP --tune "$method"
done

echo "========================================="
echo "All tuning runs completed successfully!"
echo "Now generating Performance Profile PDF plots..."

for method in "${METHODS[@]}"; do
    # Only generate plots if the CSV files were created successfully
    if [ -f "${method}_tune_cost.csv" ] && [ -f "${method}_tune_time.csv" ]; then
        python3 ./perfprof3.py -P "$method Tuning (Cost)" -X "Cost Ratio" "${method}_tune_cost.csv" "${method}_tune_cost.pdf"
        python3 ./perfprof3.py -P "$method Tuning (Time)" -X "Time Ratio" "${method}_tune_time.csv" "${method}_tune_time.pdf"
    fi
done

echo "Tuning PDF plots generated successfully!"
