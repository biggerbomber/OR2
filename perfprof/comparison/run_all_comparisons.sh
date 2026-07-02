#!/bin/bash
set -e

PROFILE_GROUPS=("EXACT")
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo "Starting performance profile comparisons..."

for group in "${PROFILE_GROUPS[@]}"; do
    echo "Running $group comparison..."
    (cd "$SCRIPT_DIR/csv" && ../../../build/TSP --perfprof "$group") > "$SCRIPT_DIR/logs/${group}_comparison.log" 2>&1
done

echo "All comparison runs completed successfully!"

for csv_file in heuristic_cost heuristic_time exact_time matheuristic_cost matheuristic_time; do
    awk -F, '
        NR == 1 { expected_fields = $1 + 1 }
        NF != expected_fields { exit 1 }
        END { if (NR != 16) exit 1 }
    ' "$SCRIPT_DIR/csv/${csv_file}.csv" || {
        echo "Invalid or incomplete CSV file: ${csv_file}.csv" >&2
        exit 1
    }
done

echo "Selecting the heuristic with the lowest mean cost..."

BEST_COLUMN=$(awk -F, '
    NR == 1 { ncols = NF; next }
    { for (i = 2; i <= NF; i++) { sums[i] += $i; counts[i]++ } }
    END {
        best = 2
        for (i = 3; i <= ncols; i++)
            if (sums[i] / counts[i] < sums[best] / counts[best]) best = i
        print best
    }
' "$SCRIPT_DIR/csv/heuristic_cost.csv")

awk -F, -v best="$BEST_COLUMN" '
    BEGIN { OFS = "," }
    NR == FNR {
        if (FNR == 1) best_name = $best
        else heuristic_cost[$1] = $best
        next
    }
    FNR == 1 { print 3, best_name, $2, $3; next }
    !($1 in heuristic_cost) {
        print "Instance mismatch while creating combined cost CSV: " $1 > "/dev/stderr"
        exit 1
    }
    { print $1, heuristic_cost[$1], $2, $3 }
' "$SCRIPT_DIR/csv/heuristic_cost.csv" "$SCRIPT_DIR/csv/matheuristic_cost.csv" > "$SCRIPT_DIR/csv/best_heuristic_vs_matheuristic_cost.csv"

echo "Generating performance profile PDF plots..."

python3 "$SCRIPT_DIR/../perfprof3.py" -P "Heuristic Comparison (Cost)" -X "Cost Ratio" --maxratio -1 "$SCRIPT_DIR/csv/heuristic_cost.csv" "$SCRIPT_DIR/pdf/heuristic_cost.pdf"
python3 "$SCRIPT_DIR/../perfprof3.py" -P "Heuristic Comparison (Time)" -X "Time Ratio" -T 60 "$SCRIPT_DIR/csv/heuristic_time.csv" "$SCRIPT_DIR/pdf/heuristic_time.pdf"
python3 "$SCRIPT_DIR/../perfprof3.py" -P "Exact Method Comparison (Time)" -X "Time Ratio" --maxratio -1 -T 60 "$SCRIPT_DIR/csv/exact_time.csv" "$SCRIPT_DIR/pdf/exact_time.pdf"
python3 "$SCRIPT_DIR/../perfprof3.py" -P "Matheuristic Comparison (Cost)" -X "Cost Ratio" --maxratio -1 "$SCRIPT_DIR/csv/matheuristic_cost.csv" "$SCRIPT_DIR/pdf/matheuristic_cost.pdf"
python3 "$SCRIPT_DIR/../perfprof3.py" -P "Matheuristic Comparison (Time)" -X "Time Ratio" --maxratio -1 -T 60 "$SCRIPT_DIR/csv/matheuristic_time.csv" "$SCRIPT_DIR/pdf/matheuristic_time.pdf"
python3 "$SCRIPT_DIR/../perfprof3.py" -P "Best Heuristic vs Matheuristics (Cost)" -X "Cost Ratio" --maxratio -1 "$SCRIPT_DIR/csv/best_heuristic_vs_matheuristic_cost.csv" "$SCRIPT_DIR/pdf/best_heuristic_vs_matheuristic_cost.pdf"
python3 "$SCRIPT_DIR/../perfprof3.py" -P "Heuristic Comparison + Hexaly (Cost)" -X "Cost Ratio" --maxratio -1 "$SCRIPT_DIR/csv/heuristic_with_hexaly_cost.csv" "$SCRIPT_DIR/pdf/heuristic_with_hexaly_cost.pdf"

echo "All performance profile PDF plots generated successfully!"
