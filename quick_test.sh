#!/bin/bash

echo "Quick Test Suite for Matrix Multiplication"
echo "=========================================="
echo ""

# إنشاء جدول النتائج
echo "| Matrix Size | Threads | Strategy | Time (s) |" > quick_results.md
echo "|-------------|---------|----------|----------|" >> quick_results.md

# اختبارات سريعة
TEST_CASES=(
    "500 4 2"   # 500x500, 4 threads, one lock
    "500 8 3"   # 500x500, 8 threads, no lock
    "1000 4 2"  # 1000x1000, 4 threads, one lock
    "1000 8 3"  # 1000x1000, 8 threads, no lock
    "1000 16 3" # 1000x1000, 16 threads, no lock
    "1500 8 2"  # 1500x1500, 8 threads, one lock
)

for TEST in "${TEST_CASES[@]}"; do
    DIM=$(echo $TEST | awk '{print $1}')
    THREADS=$(echo $TEST | awk '{print $2}')
    STRAT=$(echo $TEST | awk '{print $3}')
    
    # ترجمة مع البعد المطلوب
    sed -i "s/int DIM = [0-9]*;/int DIM = $DIM;/" final_program.c
    gcc final_program.c -o final_program -pthread -lm
    
    # تشغيل الاختبار
    echo "Testing: ${DIM}x${DIM}, $THREADS threads, Strategy $STRAT"
    OUTPUT=$(./final_program $DIM $THREADS $STRAT 2>&1)
    TIME=$(echo "$OUTPUT" | grep "Execution time" | awk '{print $3}')
    
    # تحديد اسم الاستراتيجية
    case $STRAT in
        1) STRAT_NAME="Buffer" ;;
        2) STRAT_NAME="One Lock" ;;
        3) STRAT_NAME="No Lock" ;;
    esac
    
    # إضافة إلى الجدول
    echo "| ${DIM}x${DIM} | $THREADS | $STRAT_NAME | $TIME |" >> quick_results.md
    
    echo "  Result: $TIME seconds"
    echo ""
done

echo "Quick test completed!"
echo "Results saved to quick_results.md"