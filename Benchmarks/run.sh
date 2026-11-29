#!/bin/sh
# Median of five runs for each Benchmarks row. A missing compiler is skipped.
set -eu
cd "$(dirname "$0")"
rows="ScalarAdd FloatSum ArraySum StringBuild ListSum FieldLoop OneInterface ScopeAlloc ConstWork CompileSelf"

median_of() {
    printf '%s\n' "$1" "$2" "$3" "$4" "$5" | sort -n | awk 'NR==3 { print }'
}

time_one() {
    start=$(date +%s%N)
    "$@" >/dev/null
    end=$(date +%s%N)
    echo $(( (end - start) / 1000000 ))
}

time_row() {
    row="$1"
    dir="$2"
    echo "$dir$row"
    if command -v clang >/dev/null 2>&1 && [ -f "$dir$row.c" ]; then
        clang -O3 -o "$dir$row.c.out" "$dir$row.c"
        a=$(time_one "./$dir$row.c.out")
        b=$(time_one "./$dir$row.c.out")
        c=$(time_one "./$dir$row.c.out")
        d=$(time_one "./$dir$row.c.out")
        e=$(time_one "./$dir$row.c.out")
        echo "  clang -O3 $(median_of "$a" "$b" "$c" "$d" "$e") ms"
    fi
    if command -v g++ >/dev/null 2>&1 && [ -f "$dir$row.cpp" ]; then
        extra=""
        if [ -f "$dir${row}Ops.cpp" ]; then extra="$dir${row}Ops.cpp"; fi
        g++ -O3 -o "$dir$row.cpp.out" "$dir$row.cpp" $extra
        a=$(time_one "./$dir$row.cpp.out")
        b=$(time_one "./$dir$row.cpp.out")
        c=$(time_one "./$dir$row.cpp.out")
        d=$(time_one "./$dir$row.cpp.out")
        e=$(time_one "./$dir$row.cpp.out")
        echo "  g++ -O3 $(median_of "$a" "$b" "$c" "$d" "$e") ms"
    fi
}

for row in $rows; do
    time_row "$row" ""
done

if [ -d Suite ]; then
    for src in Suite/*.rx; do
        [ -f "$src" ] || continue
        base=$(basename "$src" .rx)
        time_row "$base" "Suite/"
    done
fi
