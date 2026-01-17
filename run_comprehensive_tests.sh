#!/bin/bash

echo "================================================"
echo "COMPREHENSIVE MATRIX MULTIPLICATION TESTS"
echo "================================================"
echo ""

# إنشاء مجلد للنتائج
mkdir -p test_results
cd test_results

# إنشاء ملف CSV للنتائج
echo "Test_ID,Matrix_Dimension,Num_Threads,Strategy,Execution_Time_Seconds,Speedup,Notes" > results.csv

# تعريف المتغيرات للاختبارات
DIMENSIONS="100 500 1000 1500 2000"
THREAD_COUNTS="1 2 4 8 16"
STRATEGIES="1 2 3"  # 1=buffer, 2=one lock, 3=no lock
TEST_ID=1

echo "Running comprehensive tests..."
echo "This may take several minutes..."
echo ""

# حلقة الاختبارات
for DIM in $DIMENSIONS; do
    echo "Testing matrix dimension: ${DIM}x${DIM}"
    echo "----------------------------------------"
    
    # أولاً: وقت التنفيذ التسلسلي لهذا البعد
    echo "  Measuring serial time..."
    SERIAL_TIME=0
    # يمكنك إضافة كود لقياس الوقت التسلسلي هنا
    
    for THREADS in $THREAD_COUNTS; do
        if [ $THREADS -le $DIM ]; then
            for STRAT in $STRATEGIES; do
                # ترجمة البرنامج مع البعد الحالي
                sed -i "s/int DIM = [0-9]*;/int DIM = $DIM;/" ../final_program.c
                gcc ../final_program.c -o final_program -pthread -lm
                
                echo "    Threads: $THREADS, Strategy: $STRAT"
                
                # تشغيل البرنامج
                START_TIME=$(date +%s.%N)
                ./final_program $DIM $THREADS $STRAT > output_${TEST_ID}.txt 2>&1
                END_TIME=$(date +%s.%N)
                
                # حساب وقت التنفيذ
                EXEC_TIME=$(echo "$END_TIME - $START_TIME" | bc)
                
                # استخراج وقت التنفيذ من المخرجات
                OUTPUT_TIME=$(grep "Execution time" output_${TEST_ID}.txt | awk '{print $3}')
                
                # استخدام وقت التنفيذ من المخرجات إذا كان متاحاً
                if [ ! -z "$OUTPUT_TIME" ]; then
                    EXEC_TIME=$OUTPUT_TIME
                fi
                
                # حساب التسريع (افتراضي)
                SPEEDUP="N/A"
                if [ $THREADS -eq 1 ]; then
                    SERIAL_TIME=$EXEC_TIME
                    SPEEDUP="1.00"
                elif [ $(echo "$SERIAL_TIME > 0" | bc) -eq 1 ]; then
                    SPEEDUP=$(echo "scale=2; $SERIAL_TIME / $EXEC_TIME" | bc)
                fi
                
                # تحديد الاستراتيجية
                STRATEGY_NAME=""
                case $STRAT in
                    1) STRATEGY_NAME="Buffer" ;;
                    2) STRATEGY_NAME="One Lock" ;;
                    3) STRATEGY_NAME="No Lock" ;;
                esac
                
                # إضافة إلى CSV
                echo "$TEST_ID,${DIM}x${DIM},$THREADS,$STRATEGY_NAME,$EXEC_TIME,$SPEEDUP," >> results.csv
                
                TEST_ID=$((TEST_ID + 1))
                
                # تأخير قصير بين الاختبارات
                sleep 1
            done
        fi
    done
    echo ""
done

echo "Tests completed!"
echo "Results saved to test_results/results.csv"
echo ""

# إنشاء جداول ملخصة
echo "Creating summary tables..."
echo ""

# جدول 1: مقارنة بعدد الخيوط لبعد 1000x1000
echo "Table 1: Performance for 1000x1000 matrix" > summary.txt
echo "==========================================" >> summary.txt
echo "| Threads | Buffer Time | One Lock Time | No Lock Time | Best Speedup |" >> summary.txt
echo "|---------|-------------|---------------|--------------|--------------|" >> summary.txt

# استخراج البيانات لـ 1000x1000
for THREADS in $THREAD_COUNTS; do
    if [ $THREADS -le 1000 ]; then
        BUFFER_TIME=$(grep "1000x1000,$THREADS,1" results.csv | cut -d, -f5)
        ONELOCK_TIME=$(grep "1000x1000,$THREADS,2" results.csv | cut -d, -f5)
        NOLOCK_TIME=$(grep "1000x1000,$THREADS,3" results.csv | cut -d, -f5)
        
        # إيجاد أفضل تسريع
        TIMES="$BUFFER_TIME $ONELOCK_TIME $NOLOCK_TIME"
        MIN_TIME=$(echo "$TIMES" | tr ' ' '\n' | sort -n | head -1)
        if [ ! -z "$SERIAL_TIME" ] && [ $(echo "$SERIAL_TIME > 0" | bc) -eq 1 ]; then
            BEST_SPEEDUP=$(echo "scale=2; $SERIAL_TIME / $MIN_TIME" | bc)
        else
            BEST_SPEEDUP="N/A"
        fi
        
        printf "| %-7d | %-11s | %-13s | %-12s | %-12s |\n" \
               $THREADS $BUFFER_TIME $ONELOCK_TIME $NOLOCK_TIME $BEST_SPEEDUP >> summary.txt
    fi
done

echo "" >> summary.txt

# جدول 2: مقارنة بأبعاد مختلفة لـ 8 خيوط
echo "Table 2: Performance with 8 threads" >> summary.txt
echo "===================================" >> summary.txt
echo "| Matrix Size | Buffer Time | One Lock Time | No Lock Time | Efficiency |" >> summary.txt
echo "|-------------|-------------|---------------|--------------|------------|" >> summary.txt

for DIM in $DIMENSIONS; do
    if [ $DIM -le 2000 ]; then
        BUFFER_TIME=$(grep "${DIM}x${DIM},8,1" results.csv | cut -d, -f5)
        ONELOCK_TIME=$(grep "${DIM}x${DIM},8,2" results.csv | cut -d, -f5)
        NOLOCK_TIME=$(grep "${DIM}x${DIM},8,3" results.csv | cut -d, -f5)
        
        # حساب الكفاءة (التسريع ÷ عدد الخيوط)
        if [ ! -z "$BUFFER_TIME" ] && [ $(echo "$BUFFER_TIME > 0" | bc) -eq 1 ]; then
            # إيجاد أفضل وقت
            TIMES="$BUFFER_TIME $ONELOCK_TIME $NOLOCK_TIME"
            BEST_TIME=$(echo "$TIMES" | tr ' ' '\n' | sort -n | head -1)
            EFFICIENCY=$(echo "scale=2; ($SERIAL_TIME / $BEST_TIME) / 8" | bc 2>/dev/null || echo "N/A")
        else
            EFFICIENCY="N/A"
        fi
        
        printf "| %-11s | %-11s | %-13s | %-12s | %-10s |\n" \
               "${DIM}x${DIM}" $BUFFER_TIME $ONELOCK_TIME $NOLOCK_TIME $EFFICIENCY >> summary.txt
    fi
done

# جدول 3: أفضل استراتيجية لكل حالة
echo "" >> summary.txt
echo "Table 3: Best Strategy for Each Configuration" >> summary.txt
echo "==============================================" >> summary.txt
echo "| Matrix Size | Threads | Best Strategy | Time (s) | Speedup |" >> summary.txt
echo "|-------------|---------|---------------|----------|---------|" >> summary.txt

for DIM in $DIMENSIONS; do
    for THREADS in 2 4 8; do
        if [ $THREADS -le $DIM ]; then
            # الحصول على جميع الأوقات لهذا التكوين
            TIMES=""
            STRATEGIES_DATA=""
            for STRAT in 1 2 3; do
                TIME_DATA=$(grep "${DIM}x${DIM},$THREADS,$STRAT" results.csv)
                if [ ! -z "$TIME_DATA" ]; then
                    TIME=$(echo $TIME_DATA | cut -d, -f5)
                    STRAT_NAME=$(echo $TIME_DATA | cut -d, -f4)
                    TIMES="$TIMES $TIME"
                    STRATEGIES_DATA="$STRATEGIES_DATA $STRAT_NAME:$TIME"
                fi
            done
            
            # إيجاد أفضل استراتيجية
            if [ ! -z "$TIMES" ]; then
                # تحويل إلى قائمة وترتيب
                BEST_TIME=$(echo $TIMES | tr ' ' '\n' | sort -n | head -1)
                BEST_STRAT=""
                for ITEM in $STRATEGIES_DATA; do
                    STRAT_NAME=$(echo $ITEM | cut -d: -f1)
                    STRAT_TIME=$(echo $ITEM | cut -d: -f2)
                    if [ $(echo "$STRAT_TIME == $BEST_TIME" | bc) -eq 1 ]; then
                        BEST_STRAT=$STRAT_NAME
                        break
                    fi
                done
                
                # حساب التسريع
                if [ ! -z "$SERIAL_TIME" ] && [ $(echo "$SERIAL_TIME > 0" | bc) -eq 1 ]; then
                    SPEEDUP=$(echo "scale=2; $SERIAL_TIME / $BEST_TIME" | bc)
                else
                    SPEEDUP="N/A"
                fi
                
                printf "| %-11s | %-7d | %-13s | %-8s | %-7s |\n" \
                       "${DIM}x${DIM}" $THREADS "$BEST_STRAT" $BEST_TIME $SPEEDUP >> summary.txt
            fi
        fi
    done
done

echo ""
echo "Summary saved to test_results/summary.txt"
echo ""

# عرض عينة من النتائج
echo "Sample of results:"
echo "=================="
head -20 results.csv | column -t -s,
echo ""
echo "... (see full results in results.csv)"