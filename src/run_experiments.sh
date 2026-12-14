#!/bin/bash
# run_experiments.sh - Part D: runs E1-E7 for both versions.
# For each configuration: 1 warm-up run per version (discarded),
# then 3 recorded runs, alternating nosync/sync to reduce bias.
# Results go to ../results/results.csv and ../results/raw_output.txt
#
# Usage (inside src):
#   chmod +x run_experiments.sh
#   ./run_experiments.sh

cd "$(dirname "$0")" || exit 1
OUT=../results
mkdir -p "$OUT"
CSV="$OUT/results.csv"
LOG="$OUT/raw_output.txt"

# Compile both versions with the same optimization level (-O0).
# Stop if either fails, so no empty results are written.
gcc -O0 -Wall nosync.c -o nosync        || { echo "nosync.c failed to compile"; exit 1; }
gcc -O0 -Wall -pthread sync.c -o sync   || { echo "sync.c failed to compile"; exit 1; }

# Experiment  Processes  Updates/Process
EXPS=("E1 1 100000" "E2 2 100000" "E3 4 100000" "E4 6 100000"
      "E5 8 100000" "E6 4 250000" "E7 4 500000")

echo "exp,processes,updates,version,run,expected,final,lost,time_s" > "$CSV"
: > "$LOG"

# run_one <exp> <processes> <updates> <program> <run>
run_one() {
    out=$(./"$4" "$2" "$3") || { echo "$4 failed on $1"; exit 1; }
    printf -- "--- %s %s run %s ---\n%s\n" "$1" "$4" "$5" "$out" >> "$LOG"
    if [ "$5" != "warmup" ]; then
        final=$(echo "$out" | awk '/Final counter/ {print $3}')
        t=$(echo "$out"     | awk '/Time/          {print $3}')
        expected=$(( $2 * $3 ))
        echo "$1,$2,$3,$4,$5,$expected,$final,$(( expected - final )),$t" >> "$CSV"
    fi
}

for e in "${EXPS[@]}"; do
    set -- $e
    echo "Running $1 ($2 processes x $3 updates)..."
    run_one "$1" "$2" "$3" nosync warmup
    run_one "$1" "$2" "$3" sync   warmup
    for r in 1 2 3; do
        run_one "$1" "$2" "$3" nosync "$r"
        run_one "$1" "$2" "$3" sync   "$r"
    done
done

echo
echo "Outlier check (runs more than 20% from their average are flagged):"
awk -F, 'NR > 1 {
    k = $1 " " $4; s[k] += $9; n[k]++; v[k, n[k]] = $9
} END {
    for (k in s) {
        a = s[k] / n[k]; flag = ""
        for (i = 1; i <= n[k]; i++) {
            d = v[k, i] - a; if (d < 0) d = -d
            if (a > 0 && d / a > 0.2) flag = "   <-- outlier, repeat this one"
        }
        printf "%-10s avg = %.6f s%s\n", k, a, flag
    }
}' "$CSV" | sort

echo
echo "Summary (A = without sync, B = with sync, times are averages of 3 runs):"
awk -F, 'NR > 1 {
    k = $1; ex[k] = $6
    if (!(k in seen)) { seen[k] = 1; order[++m] = k; proc[k] = $2; upd[k] = $3 }
    if ($4 == "nosync") { tn[k] += $9; nn[k]++; fa[k] += $7; if ($8 != 0) bad[k]++ }
    else                { ts[k] += $9; ns[k]++; if ($8 != 0) sbad[k]++ }
} END {
    printf "%-4s %-5s %-9s %-9s %-11s %-9s %-8s %-10s %-10s %-9s %s\n",
           "Exp", "Proc", "Upd/Proc", "Expected", "A avg final", "A lost", "A wrong",
           "T_no_sync", "T_sync", "B correct", "Overhead%"
    for (i = 1; i <= m; i++) {
        k = order[i]; a = tn[k] / nn[k]; b = ts[k] / ns[k]; f = fa[k] / nn[k]
        printf "%-4s %-5d %-9d %-9d %-11.0f %-9.0f %-8s %-10.6f %-10.6f %-9s %.1f\n",
               k, proc[k], upd[k], ex[k], f, ex[k] - f, (bad[k] + 0) "/" nn[k],
               a, b, (sbad[k] ? "NO" : "YES"), (b - a) / a * 100
    }
}' "$CSV"

echo
echo "Zombie check (nosync/sync processes left as zombies):"
z=$(ps -eo pid,ppid,stat,comm | awk '$3 ~ /^Z/ && ($4 == "nosync" || $4 == "sync")')
if [ -z "$z" ]; then echo "  none"; else echo "$z"; fi
echo "Leftover semaphore check (/dev/shm):"
sem=$(ls /dev/shm 2>/dev/null | grep cs330)
if [ -z "$sem" ]; then echo "  none"; else echo "  $sem"; fi

echo
echo "Saved: $CSV and $LOG"
