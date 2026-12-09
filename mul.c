/*
 * mul.c - Matrix multiply C = A * B
 *
 * Each multiply function must have a prototype of the form:
 * void mul(int M, int N, int A[N][M], int B[M][N], int C[N][N]);
 *
 * A multiply function is evaluated by counting the number of misses
 * on a 1KB direct mapped cache with a block size of 32 bytes.
 */
#include <stdio.h>
#include "cachelab.h"

int is_mul(int M, int N, int A[N][M], int B[M][N], int C[N][N]);

/*
 * mul_submit - This is the solution multiply function that you will be
 *     graded on for Part C of the assignment. Do not change the
 *     description string "Multiply submission", as the driver searches
 *     for that string to identify the multiply function to be graded.
 *     C starts out holding garbage, so every element of C must be written.
 */
char mul_submit_desc[] = "Multiply submission";
void mul_submit(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    /* A 2-by-8 output tile reuses B for two rows; sums stay local. */
    int i, j, k, a, b;
    int s0, s1, s2, s3, s4, s5, s6, s7, s8, s9, s10, s11, s12, s13, s14, s15;
    for (i=0; i+1<N; i+=2) {
        for (j=0; j+7<N; j+=8) {
            s0=s1=s2=s3=s4=s5=s6=s7=s8=s9=s10=s11=s12=s13=s14=s15=0;
            for (k=0; k<M; ++k) {
                a=A[i][k]; b=A[i+1][k];
                s0+=a*B[k][j+0]; s8+=b*B[k][j+0];
                s1+=a*B[k][j+1]; s9+=b*B[k][j+1];
                s2+=a*B[k][j+2]; s10+=b*B[k][j+2];
                s3+=a*B[k][j+3]; s11+=b*B[k][j+3];
                s4+=a*B[k][j+4]; s12+=b*B[k][j+4];
                s5+=a*B[k][j+5]; s13+=b*B[k][j+5];
                s6+=a*B[k][j+6]; s14+=b*B[k][j+6];
                s7+=a*B[k][j+7]; s15+=b*B[k][j+7];
            }
            C[i][j+0]=s0; C[i+1][j+0]=s8;
            C[i][j+1]=s1; C[i+1][j+1]=s9;
            C[i][j+2]=s2; C[i+1][j+2]=s10;
            C[i][j+3]=s3; C[i+1][j+3]=s11;
            C[i][j+4]=s4; C[i+1][j+4]=s12;
            C[i][j+5]=s5; C[i+1][j+5]=s13;
            C[i][j+6]=s6; C[i+1][j+6]=s14;
            C[i][j+7]=s7; C[i+1][j+7]=s15;
        }
        for (; j<N; ++j) {
            s0=s1=0;
            for (k=0; k<M; ++k) {
                s0+=A[i][k]*B[k][j]; s1+=A[i+1][k]*B[k][j];
            }
            C[i][j]=s0; C[i+1][j]=s1;
        }
    }
    for (; i<N; ++i) for (j=0; j<N; ++j) {
        s0=0;
        for (k=0; k<M; ++k) s0+=A[i][k]*B[k][j];
        C[i][j]=s0;
    }
}

/*
 * mul - A simple baseline multiply function, not optimized for the cache.
 */
char mul_desc[] = "Simple i-j-k multiply";
void mul(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, tmp;

    for (i = 0; i < N; i++) {
        for (j = 0; j < N; j++) {
            tmp = 0;
            for (k = 0; k < M; k++)
                tmp += A[i][k] * B[k][j];
            C[i][j] = tmp;
        }
    }
}

/*
 * registerFunctions - This function registers your multiply functions
 *     with the driver. At runtime, the driver will evaluate each of the
 *     registered functions and summarize their performance. This is a
 *     handy way to experiment with different multiply strategies.
 */
void registerFunctions()
{
    /* Register your solution function */
    registerMulFunction(mul_submit, mul_submit_desc);

    /* Register any additional multiply functions */
    registerMulFunction(mul, mul_desc);
}

/*
 * is_mul - This helper function checks if C is the product of A and B.
 *     You can check the correctness of your multiply by calling it
 *     before returning from the multiply function.
 */
int is_mul(int M, int N, int A[N][M], int B[M][N], int C[N][N])
{
    int i, j, k, num;

    for (i = 0; i < N; i++) {
        for (j = 0; j < N; j++) {
            num = 0;
            for (k = 0; k < M; k++)
                num += A[i][k] * B[k][j];
            if (num != C[i][j])
                return 0;
        }
    }
    return 1;
}
