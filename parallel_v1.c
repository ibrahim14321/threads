#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <pthread.h>

#define DIM 1000

long matrix_a[DIM][DIM];
long matrix_b[DIM][DIM];
long matrix_c[DIM][DIM];

void init() {
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            matrix_a[i][j] = i + j;
            matrix_b[i][j] = i - j;
            matrix_c[i][j] = 0;
        }
    }
}

void *multiply(void *arg) {
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            for(int k = 0; k < DIM; k++) {
                matrix_c[i][j] += matrix_a[i][k] * matrix_b[k][j];
            }
        }
    }
    return NULL;
}

void print() {
    FILE *fp = fopen("parallel_v1.txt", "w");
    for(int i = 0; i < DIM; i++) {
        for(int j = 0; j < DIM; j++) {
            fprintf(fp, "%ld\n", matrix_c[i][j]);
        }
    }
    fclose(fp);
}

int main() {
    pthread_t thread;
    struct timeval start, end;
    long seconds, microseconds;
    double elapsed;
    
    init();
    
    gettimeofday(&start, NULL);
    pthread_create(&thread, NULL, multiply, NULL);
    pthread_join(thread, NULL);
    gettimeofday(&end, NULL);
    
    seconds = end.tv_sec - start.tv_sec;
    microseconds = end.tv_usec - start.tv_usec;
    elapsed = seconds + microseconds * 1e-6;
    printf("Multiplication time with 1 thread: %f seconds\n", elapsed);
    
    print();
    
    // مقارنة النتائج مع النسخة التسلسلية
    system("diff parallel_v1.txt serial.txt");
    
    return 0;
}