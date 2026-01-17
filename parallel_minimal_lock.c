#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <pthread.h>
#include <string.h>

#define DIM 1000
#define NUM_THREADS 10

// هيكل البيانات لكل خيط
typedef struct {
    long *local_buffer;     // مخزن مؤقت محلي للخيط
    int buffer_size;        // حجم المخزن المؤقت
    int thread_id;          // معرف الخيط
    int start_row;          // صف البداية
    int end_row;            // صف النهاية
    int total_rows;         // عدد الصفوف لهذا الخيط
    int buffer_offset;      // إزاحة البافر الحالية
} thread_data_t;

// المتغيرات العامة
long matrix_a[DIM][DIM];
long matrix_b[DIM][DIM];
long matrix_c[DIM][DIM];

pthread_mutex_t global_lock;  // قفل واحد فقط للتحديثات النهائية

// دالة تهيئة المصفوفات
void init_matrices() {
    printf("Initializing %dx%d matrices...\n", DIM, DIM);
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            matrix_a[i][j] = i + j;
            matrix_b[i][j] = i - j;
            matrix_c[i][j] = 0;
        }
    }
}

// دالة مساعدة لتحديث البافر
void update_global_matrix(thread_data_t *data, int elements_to_update, int start_offset) {
    pthread_mutex_lock(&global_lock);
    for(int idx = 0; idx < elements_to_update; idx++) {
        int global_idx = start_offset + idx;
        int row = data->start_row + (global_idx / DIM);
        int col = global_idx % DIM;
        matrix_c[row][col] = data->local_buffer[idx];
    }
    pthread_mutex_unlock(&global_lock);
}

// دالة الضرب مع تقليل القفل إلى الحد الأدنى
void *multiply_minimal_lock(void *arg) {
    thread_data_t *data = (thread_data_t *)arg;
    int buffer_pos = 0;
    int total_elements = data->total_rows * DIM;
    int elements_processed = 0;
    
    // حساب محلي بدون أقفال
    for(int i = data->start_row; i < data->end_row; i++) {
        for(int j = 0; j < DIM; j++) {
            long sum = 0;
            for(int k = 0; k < DIM; k++) {
                sum += matrix_a[i][k] * matrix_b[k][j];
            }
            
            // تخزين في المخزن المؤقت المحلي
            data->local_buffer[buffer_pos++] = sum;
            elements_processed++;
            
            // إذا وصل المخزن المؤقت إلى سعة معينة، قم بالتحديث
            if (buffer_pos >= data->buffer_size && data->buffer_size > 0) {
                update_global_matrix(data, buffer_pos, elements_processed - buffer_pos);
                buffer_pos = 0;  // إعادة تعيين البافر
            }
        }
    }
    
    // تحديث ما تبقى
    if (buffer_pos > 0) {
        update_global_matrix(data, buffer_pos, elements_processed - buffer_pos);
    }
    
    return NULL;
}

// الحل المثالي: تجميع كامل ثم تحديث واحد فقط
void *multiply_one_lock_per_thread(void *arg) {
    thread_data_t *data = (thread_data_t *)arg;
    
    // حساب كامل بدون أقفال
    int local_idx = 0;
    for(int i = data->start_row; i < data->end_row; i++) {
        for(int j = 0; j < DIM; j++) {
            long sum = 0;
            for(int k = 0; k < DIM; k++) {
                sum += matrix_a[i][k] * matrix_b[k][j];
            }
            // تخزين في المخزن المؤقت المحلي
            data->local_buffer[local_idx++] = sum;
        }
    }
    
    // تحديث واحد فقط للمصفوفة الرئيسية
    pthread_mutex_lock(&global_lock);
    local_idx = 0;
    for(int i = data->start_row; i < data->end_row; i++) {
        for(int j = 0; j < DIM; j++) {
            matrix_c[i][j] = data->local_buffer[local_idx++];
        }
    }
    pthread_mutex_unlock(&global_lock);
    
    return NULL;
}

// اختبار الأداء مع تقنيات مختلفة
double test_with_strategy(int strategy, int buffer_size) {
    pthread_t threads[NUM_THREADS];
    thread_data_t thread_data[NUM_THREADS];
    
    // تهيئة القفل
    pthread_mutex_init(&global_lock, NULL);
    
    // تخصيص ذاكرة للخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        thread_data[i].thread_id = i;
        thread_data[i].buffer_size = buffer_size;
        
        // حساب عدد الصفوف لهذا الخيط
        int rows_per_thread = (DIM + NUM_THREADS - 1) / NUM_THREADS;
        int start = i * rows_per_thread;
        int end = (start + rows_per_thread) < DIM ? (start + rows_per_thread) : DIM;
        int rows_for_this_thread = end - start;
        
        thread_data[i].start_row = start;
        thread_data[i].end_row = end;
        thread_data[i].total_rows = rows_for_this_thread;
        thread_data[i].buffer_offset = 0;
        
        // تخصيص ذاكرة للمخزن المؤقت المحلي
        // إذا كان buffer_size = 0، نخصص ذاكرة لجميع العناصر
        int buffer_needed = (buffer_size == 0) ? 
                            rows_for_this_thread * DIM : 
                            buffer_size;
        
        thread_data[i].local_buffer = (long *)malloc(buffer_needed * sizeof(long));
        if (!thread_data[i].local_buffer) {
            fprintf(stderr, "Memory allocation failed for thread %d\n", i);
            exit(1);
        }
    }
    
    struct timeval start, end;
    gettimeofday(&start, NULL);
    
    // إنشاء الخيوط بناءً على الاستراتيجية
    for(int i = 0; i < NUM_THREADS; i++) {
        if (strategy == 1) {
            pthread_create(&threads[i], NULL, multiply_minimal_lock, &thread_data[i]);
        } else {
            pthread_create(&threads[i], NULL, multiply_one_lock_per_thread, &thread_data[i]);
        }
    }
    
    // انتظار الخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    
    gettimeofday(&end, NULL);
    
    // تحرير الذاكرة
    for(int i = 0; i < NUM_THREADS; i++) {
        free(thread_data[i].local_buffer);
    }
    
    pthread_mutex_destroy(&global_lock);
    
    return (end.tv_sec - start.tv_sec) + (end.tv_usec - start.tv_usec) / 1000000.0;
}

// التحقق من صحة النتائج
int verify_results() {
    int errors = 0;
    FILE *serial_fp = fopen("serial.txt", "r");
    if (!serial_fp) {
        printf("Error: serial.txt not found. Run serial program first.\n");
        return -1;
    }
    
    long serial_val;
    for(int i = 0; i < DIM && errors < 10; i++) {
        for(int j = 0; j < DIM && errors < 10; j++) {
            if (fscanf(serial_fp, "%ld", &serial_val) != 1) {
                break;
            }
            if (serial_val != matrix_c[i][j]) {
                errors++;
                if (errors <= 3) {
                    printf("  Mismatch at [%d][%d]: expected %ld, got %ld\n", 
                           i, j, serial_val, matrix_c[i][j]);
                }
            }
        }
    }
    
    fclose(serial_fp);
    return errors;
}

// الحل الأمثل: لا حاجة لأقفال عند تقسيم العمل بشكل صحيح
void *multiply_no_lock_needed(void *arg) {
    thread_data_t *data = (thread_data_t *)arg;
    
    // كل خيط يعمل على صفوف مختلفة بدون تداخل
    for(int i = data->start_row; i < data->end_row; i++) {
        for(int j = 0; j < DIM; j++) {
            long sum = 0;
            for(int k = 0; k < DIM; k++) {
                sum += matrix_a[i][k] * matrix_b[k][j];
            }
            // الكتابة مباشرة بدون قفل لأن الصفوف غير متداخلة
            matrix_c[i][j] = sum;
        }
    }
    
    return NULL;
}

double test_no_lock_strategy() {
    pthread_t threads[NUM_THREADS];
    thread_data_t thread_data[NUM_THREADS];
    
    // توزيع الصفوف بدون تداخل
    int rows_per_thread = DIM / NUM_THREADS;
    for(int i = 0; i < NUM_THREADS; i++) {
        thread_data[i].thread_id = i;
        thread_data[i].start_row = i * rows_per_thread;
        thread_data[i].end_row = (i == NUM_THREADS - 1) ? DIM : (i + 1) * rows_per_thread;
    }
    
    struct timeval start, end;
    gettimeofday(&start, NULL);
    
    // إنشاء الخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        pthread_create(&threads[i], NULL, multiply_no_lock_needed, &thread_data[i]);
    }
    
    // انتظار الخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    
    gettimeofday(&end, NULL);
    
    return (end.tv_sec - start.tv_sec) + (end.tv_usec - start.tv_usec) / 1000000.0;
}

// البرنامج الرئيسي
int main() {
    printf("=========================================\n");
    printf("MINIMAL LOCK CONTENTION TEST (CORRECTED)\n");
    printf("Matrix Dimension: %dx%d\n", DIM, DIM);
    printf("Number of threads: %d\n", NUM_THREADS);
    printf("=========================================\n\n");
    
    // تهيئة المصفوفات
    init_matrices();
    
    // اختبار 1: تحديث واحد فقط لكل خيط
    printf("\n1. TEST: One lock per thread (optimal)\n");
    printf("----------------------------------------\n");
    double time1 = test_with_strategy(2, 0);  // استراتيجية 2: تحديث واحد
    printf("Time: %.3f seconds\n", time1);
    int errors1 = verify_results();
    printf("Errors: %d\n", errors1);
    
    // إعادة تهيئة المصفوفة الناتجة
    memset(matrix_c, 0, sizeof(matrix_c));
    
    // اختبار 2: لا حاجة لأقفال (تقسيم العمل بدون تداخل)
    printf("\n2. TEST: No locks needed (best)\n");
    printf("----------------------------------\n");
    double time2 = test_no_lock_strategy();
    printf("Time: %.3f seconds\n", time2);
    int errors2 = verify_results();
    printf("Errors: %d\n", errors2);
    
    // إعادة تهيئة المصفوفة الناتجة
    memset(matrix_c, 0, sizeof(matrix_c));
    
    // اختبار 3: تحديثات متعددة مع buffer
    printf("\n3. TEST: Multiple updates with buffer\n");
    printf("---------------------------------------\n");
    printf("Testing different buffer sizes:\n");
    
    int buffer_sizes[] = {100, 500, 1000, 5000, 10000};
    for(int i = 0; i < 5; i++) {
        memset(matrix_c, 0, sizeof(matrix_c));
        double time = test_with_strategy(1, buffer_sizes[i]);
        int errors = verify_results();
        if (errors == 0) {
            printf("  Buffer size %6d: %.3f seconds, ✓ No errors\n", 
                   buffer_sizes[i], time);
        } else {
            printf("  Buffer size %6d: %.3f seconds, ✗ %d errors\n", 
                   buffer_sizes[i], time, errors);
        }
    }
    
    // حساب وتحليل الأداء
    printf("\n=========================================\n");
    printf("PERFORMANCE ANALYSIS\n");
    printf("=========================================\n");
    
    // الحصول على الوقت التسلسلي
    double serial_time = 4.306;  // من نتائجك السابقة
    
    printf("Serial time (baseline): %.3f seconds\n", serial_time);
    printf("Parallel with one lock per thread: %.3f seconds (Speedup: %.2fx)\n", 
           time1, serial_time / time1);
    printf("Parallel with no locks: %.3f seconds (Speedup: %.2fx)\n", 
           time2, serial_time / time2);
    
    // توصيات
    printf("\n=========================================\n");
    printf("RECOMMENDATIONS\n");
    printf("=========================================\n");
    printf("1. Best approach: Partition work so no locks are needed\n");
    printf("2. Second best: Use one lock per thread for final update\n");
    printf("3. Avoid: Locking for each element update\n");
    printf("4. Optimal thread count: Match number of CPU cores\n");
    
    return 0;
}