#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <pthread.h>

#define DIM 1000
#define NUM_THREADS 10

long matrix_a[DIM][DIM];
long matrix_b[DIM][DIM];
long matrix_c[DIM][DIM];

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
            for(int k = range->start; k < range->end; k++) {
                matrix_c[i][j] += matrix_a[i][k] * matrix_b[k][j];
            }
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
    FILE *fp = fopen("parallel_result.txt", "w");
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            fprintf(fp, "%ld\n", matrix_c[i][j]);
        }
    }
    fclose(fp);
    printf("Result saved to parallel_result.txt\n");
}

int main() {
    pthread_t threads[NUM_THREADS];
    struct thread_args work_ranges[NUM_THREADS];
    int range_size = DIM / NUM_THREADS;
    
    struct timeval start_total, end_total, start_mult, end_mult;
    double total_time, mult_time;
    
    printf("=== Parallel Matrix Multiplication ===\n");
    printf("Matrix Dimension: %dx%d\n", DIM, DIM);
    printf("Number of threads: %d\n\n", NUM_THREADS);
    
    // بداية الوقت الكلي
    gettimeofday(&start_total, NULL);
    
    init();
    
    // توزيع العمل بين الخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        work_ranges[i].start = i * range_size;
        work_ranges[i].end = (i == NUM_THREADS - 1) ? DIM : (i + 1) * range_size;
    }
    
    // بداية وقت الضرب
    gettimeofday(&start_mult, NULL);
    
    // إنشاء الخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        pthread_create(&threads[i], NULL, multiply, &work_ranges[i]);
    }
    
    // انتظار انتهاء جميع الخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }
    
    // نهاية وقت الضرب
    gettimeofday(&end_mult, NULL);
    
    print_first_10();
    save_result();
    
    // نهاية الوقت الكلي
    gettimeofday(&end_total, NULL);
    
    // حساب الأوقات
    mult_time = (end_mult.tv_sec - start_mult.tv_sec) + 
                (end_mult.tv_usec - start_mult.tv_usec) / 1000000.0;
    total_time = (end_total.tv_sec - start_total.tv_sec) + 
                 (end_total.tv_usec - start_total.tv_usec) / 1000000.0;
    
    printf("\n=== Performance Results ===\n");
    printf("Multiplication time: %.3f seconds\n", mult_time);
    printf("Total execution time: %.3f seconds\n", total_time);
    
    // اختصار التحقق من الصحة
    printf("\n=== Verification ===\n");
    printf("Running quick verification...\n");
    
    // اختصار: مقارنة العناصر الأولى فقط
    int errors = 0;
    FILE *serial_fp = fopen("serial.txt", "r");
    if (serial_fp) {
        long serial_val;
        for(int i = 0; i < 10; i++) {
            fscanf(serial_fp, "%ld", &serial_val);
            if (serial_val != matrix_c[0][i]) {
                errors++;
                printf("Mismatch at element [0][%d]: parallel=%ld, serial=%ld\n", 
                       i, matrix_c[0][i], serial_val);
            }
        }
        fclose(serial_fp);
        
        if (errors == 0) {
            printf("First 10 elements match ✓\n");
            printf("Note: Run 'diff parallel_result.txt serial.txt' for full verification\n");
        } else {
            printf("Found %d errors in first 10 elements ✗\n", errors);
        }
    } else {
        printf("Warning: serial.txt not found. Run serial program first.\n");
    }
    
    return 0;
}