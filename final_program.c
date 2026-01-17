#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <pthread.h>
#include <string.h>

// يمكن تغيير هذه القيم من سطر الأوامر
int DIM = 1500;
int NUM_THREADS = 10;
int STRATEGY = 2;  // 1=buffer, 2=one lock, 3=no lock

// هيكل البيانات لكل خيط
typedef struct {
    long *local_buffer;
    int buffer_size;
    int thread_id;
    int start_row;
    int end_row;
    int total_rows;
} thread_data_t;

// المتغيرات العامة
long **matrix_a;
long **matrix_b;
long **matrix_c;

pthread_mutex_t global_lock;

// دالة تهيئة المصفوفات الديناميكية
void init_matrices(int dim) {
    matrix_a = (long **)malloc(dim * sizeof(long *));
    matrix_b = (long **)malloc(dim * sizeof(long *));
    matrix_c = (long **)malloc(dim * sizeof(long *));
    
    for(int i = 0; i < dim; i++) {
        matrix_a[i] = (long *)malloc(dim * sizeof(long));
        matrix_b[i] = (long *)malloc(dim * sizeof(long));
        matrix_c[i] = (long *)malloc(dim * sizeof(long));
        
        for(int j = 0; j < dim; j++) {
            matrix_a[i][j] = i + j;
            matrix_b[i][j] = i - j;
            matrix_c[i][j] = 0;
        }
    }
}

// تحرير الذاكرة
void free_matrices(int dim) {
    for(int i = 0; i < dim; i++) {
        free(matrix_a[i]);
        free(matrix_b[i]);
        free(matrix_c[i]);
    }
    free(matrix_a);
    free(matrix_b);
    free(matrix_c);
}

// دالة الضرب مع buffer
void *multiply_with_buffer(void *arg) {
    thread_data_t *data = (thread_data_t *)arg;
    int buffer_pos = 0;
    int elements_processed = 0;
    int dim = DIM;
    
    for(int i = data->start_row; i < data->end_row; i++) {
        for(int j = 0; j < dim; j++) {
            long sum = 0;
            for(int k = 0; k < dim; k++) {
                sum += matrix_a[i][k] * matrix_b[k][j];
            }
            
            data->local_buffer[buffer_pos++] = sum;
            elements_processed++;
            
            if (buffer_pos >= data->buffer_size && data->buffer_size > 0) {
                pthread_mutex_lock(&global_lock);
                for(int idx = 0; idx < buffer_pos; idx++) {
                    int global_idx = (elements_processed - buffer_pos) + idx;
                    int row = data->start_row + (global_idx / dim);
                    int col = global_idx % dim;
                    matrix_c[row][col] = data->local_buffer[idx];
                }
                pthread_mutex_unlock(&global_lock);
                buffer_pos = 0;
            }
        }
    }
    
    if (buffer_pos > 0) {
        pthread_mutex_lock(&global_lock);
        for(int idx = 0; idx < buffer_pos; idx++) {
            int global_idx = (elements_processed - buffer_pos) + idx;
            int row = data->start_row + (global_idx / dim);
            int col = global_idx % dim;
            matrix_c[row][col] = data->local_buffer[idx];
        }
        pthread_mutex_unlock(&global_lock);
    }
    
    return NULL;
}

// دالة الضرب مع تحديث واحد
void *multiply_one_lock(void *arg) {
    thread_data_t *data = (thread_data_t *)arg;
    int dim = DIM;
    int local_idx = 0;
    
    for(int i = data->start_row; i < data->end_row; i++) {
        for(int j = 0; j < dim; j++) {
            long sum = 0;
            for(int k = 0; k < dim; k++) {
                sum += matrix_a[i][k] * matrix_b[k][j];
            }
            data->local_buffer[local_idx++] = sum;
        }
    }
    
    pthread_mutex_lock(&global_lock);
    local_idx = 0;
    for(int i = data->start_row; i < data->end_row; i++) {
        for(int j = 0; j < dim; j++) {
            matrix_c[i][j] = data->local_buffer[local_idx++];
        }
    }
    pthread_mutex_unlock(&global_lock);
    
    return NULL;
}

// دالة الضرب بدون أقفال
void *multiply_no_lock(void *arg) {
    thread_data_t *data = (thread_data_t *)arg;
    int dim = DIM;
    
    for(int i = data->start_row; i < data->end_row; i++) {
        for(int j = 0; j < dim; j++) {
            long sum = 0;
            for(int k = 0; k < dim; k++) {
                sum += matrix_a[i][k] * matrix_b[k][j];
            }
            matrix_c[i][j] = sum;
        }
    }
    
    return NULL;
}

// دالة قياس الأداء
double run_multiplication(int strategy, int buffer_size) {
    pthread_t threads[NUM_THREADS];
    thread_data_t thread_data[NUM_THREADS];
    
    pthread_mutex_init(&global_lock, NULL);
    
    int rows_per_thread = (DIM + NUM_THREADS - 1) / NUM_THREADS;
    
    // تخصيص ذاكرة للخيوط
    for(int i = 0; i < NUM_THREADS; i++) {
        thread_data[i].thread_id = i;
        thread_data[i].buffer_size = buffer_size;
        
        int start = i * rows_per_thread;
        int end = (start + rows_per_thread) < DIM ? (start + rows_per_thread) : DIM;
        int rows = end - start;
        
        thread_data[i].start_row = start;
        thread_data[i].end_row = end;
        thread_data[i].total_rows = rows;
        
        // تخصيص الذاكرة المناسبة
        int buffer_needed = (buffer_size == 0) ? rows * DIM : buffer_size;
        thread_data[i].local_buffer = (long *)malloc(buffer_needed * sizeof(long));
    }
    
    struct timeval start, end;
    gettimeofday(&start, NULL);
    
    // إنشاء الخيوط بناءً على الاستراتيجية
    for(int i = 0; i < NUM_THREADS; i++) {
        if (strategy == 1) {
            pthread_create(&threads[i], NULL, multiply_with_buffer, &thread_data[i]);
        } else if (strategy == 2) {
            pthread_create(&threads[i], NULL, multiply_one_lock, &thread_data[i]);
        } else {
            pthread_create(&threads[i], NULL, multiply_no_lock, &thread_data[i]);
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

// البرنامج الرئيسي
int main(int argc, char *argv[]) {
    // قراءة المعطيات من سطر الأوامر
    if (argc >= 4) {
        DIM = atoi(argv[1]);
        NUM_THREADS = atoi(argv[2]);
        STRATEGY = atoi(argv[3]);
    }
    
    printf("=========================================\n");
    printf("FINAL MATRIX MULTIPLICATION TEST\n");
    printf("=========================================\n");
    printf("Matrix Dimension: %dx%d\n", DIM, DIM);
    printf("Number of threads: %d\n", NUM_THREADS);
    printf("Strategy: ");
    if (STRATEGY == 1) printf("Buffer updates\n");
    else if (STRATEGY == 2) printf("One lock per thread\n");
    else printf("No locks needed\n");
    printf("=========================================\n\n");
    
    // تهيئة المصفوفات
    init_matrices(DIM);
    
    // تنفيذ الضرب وقياس الوقت
    double execution_time = run_multiplication(STRATEGY, 0);
    
    printf("Execution time: %.3f seconds\n", execution_time);
    
    // تحرير الذاكرة
    free_matrices(DIM);
    
    return 0;
}