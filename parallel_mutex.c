#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <pthread.h>

#define DIM 1000
#define NUM_THREADS 10

long matrix_a[DIM][DIM];
long matrix_b[DIM][DIM];
long matrix_c[DIM][DIM];

pthread_mutex_t lock;  // تعريف القفل (mutex)

struct thread_args {
    int start;
    int end;
};

void init() {
    printf("Initializing matrices (%dx%d)...\n", DIM, DIM);
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            matrix_a[i][j] = i + j;
            matrix_b[i][j] = i - j;
            matrix_c[i][j] = 0;
        }
    }
}

void *multiply(void *arg) {
    struct thread_args *range = (struct thread_args *) arg;
    
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            // حساب المجموع الجزئي في متغير محلي
            long partial_sum = 0;
            for(int k = range->start; k < range->end; k++) {
                partial_sum += matrix_a[i][k] * matrix_b[k][j];
            }
            
            // قفل للوصول إلى الذاكرة المشتركة
            pthread_mutex_lock(&lock);
            matrix_c[i][j] += partial_sum;
            pthread_mutex_unlock(&lock);
        }
    }
    return NULL;
}

void print_first_10() {
    printf("\nFirst 10 elements of result matrix:\n");
    for(int i = 0; i < 10; i++) {
        printf("matrix_c[0][%d] = %ld\n", i, matrix_c[0][i]);
    }
}

void save_result() {
    FILE *fp = fopen("parallel_mutex.txt", "w");
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            fprintf(fp, "%ld\n", matrix_c[i][j]);
        }
    }
    fclose(fp);
    printf("Result saved to parallel_mutex.txt\n");
}

int main() {
    pthread_t threads[NUM_THREADS];
    struct thread_args work_ranges[NUM_THREADS];
    int range_size = DIM / NUM_THREADS;
    
    struct timeval start_total, end_total, start_mult, end_mult;
    double total_time, mult_time;
    
    // تهيئة القفل (mutex)
    pthread_mutex_init(&lock, NULL);
    
    printf("=== Parallel Matrix Multiplication with Mutex ===\n");
    printf("Matrix Dimension: %dx%d\n", DIM, DIM);
    printf("Number of threads: %d\n\n", NUM_THREADS);
    
    gettimeofday(&start_total, NULL);
    
    init();
    
    // توزيع العمل بين الخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        work_ranges[i].start = i * range_size;
        work_ranges[i].end = (i == NUM_THREADS - 1) ? DIM : (i + 1) * range_size;
    }
    
    gettimeofday(&start_mult, NULL);
    
    // إنشاء الخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        pthread_create(&threads[i], NULL, multiply, &work_ranges[i]);
    }
    
    // انتظار انتهاء جميع الخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    
    gettimeofday(&end_mult, NULL);
    
    print_first_10();
    save_result();
    
    gettimeofday(&end_total, NULL);
    
    // حساب الأوقات
    mult_time = (end_mult.tv_sec - start_mult.tv_sec) + 
                (end_mult.tv_usec - start_mult.tv_usec) / 1000000.0;
    total_time = (end_total.tv_sec - start_total.tv_sec) + 
                 (end_total.tv_usec - start_total.tv_usec) / 1000000.0;
    
    printf("\n=== Performance Results ===\n");
    printf("Multiplication time: %.3f seconds\n", mult_time);
    printf("Total execution time: %.3f seconds\n", total_time);
    
    // تدمير القفل
    pthread_mutex_destroy(&lock);
    
    // التحقق من الصحة
    printf("\n=== Verification ===\n");
    printf("Running verification...\n");
    
    int errors = 0;
    FILE *serial_fp = fopen("serial.txt", "r");
    if (serial_fp) {
        long serial_val;
        for(int i = 0; i < DIM; i++) {
            for(int j = 0; j < DIM; j++) {
                fscanf(serial_fp, "%ld", &serial_val);
                if (serial_val != matrix_c[i][j]) {
                    errors++;
                    if (errors <= 5) {  // عرض أول 5 أخطاء فقط
                        printf("Mismatch at element [%d][%d]: parallel=%ld, serial=%ld\n", 
                               i, j, matrix_c[i][j], serial_val);
                    }
                }
            }
        }
        fclose(serial_fp);
        
        if (errors == 0) {
            printf("✓ All results match perfectly!\n");
        } else {
            printf("✗ Found %d errors\n", errors);
        }
    } else {
        printf("Warning: serial.txt not found. Run serial program first.\n");
    }
    
    return 0;
}