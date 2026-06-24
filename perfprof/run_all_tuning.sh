#!/bin/bash
set -e

METHODS=("GRASP" "VNS" "GENETIC_ALGORITHM" "TABOO_SEARCH" "HARD_FIXING" "LOCAL_BRANCHING")

echo "Starting parameter tuning for all methods in PARALLEL..."

for method in "${METHODS[@]}"; do
    echo "Launching tuning for $method in the background..."
    ../build/TSP --tune "$method" > "${method}_tuning.log" 2>&1 &
done

echo "All 6 methods launched! Waiting for them to finish... (You can check their progress in the *_tuning.log files)"
wait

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
