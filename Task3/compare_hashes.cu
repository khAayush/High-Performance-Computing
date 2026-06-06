#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cuda_runtime.h>

#define HASH_LEN 92                
#define RAW_LEN 4                  
#define TOTAL_CUDA_PASSWORDS 67600

__global__ void crackKernel(
    char *file_hashes,
    int total_file_hashes,
    char *cuda_hashes,
    char *results,
    int *found_flags
) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= total_file_hashes) return;

    char *target_hash = &file_hashes[idx * HASH_LEN];

    for (int j = 0; j < TOTAL_CUDA_PASSWORDS; j++) {

        char *candidate_hash = &cuda_hashes[j * HASH_LEN];

        int match = 1;
        for (int k = 0; k < HASH_LEN; k++) {
            if (target_hash[k] != candidate_hash[k]) {
                match = 0;
                break;
            }
        }

        if (match) {
            found_flags[idx] = 1;

            char *res = &results[idx * RAW_LEN];

            res[0] = 'a' + (j / 2600);
            res[1] = 'a' + (j / 100) % 26;
            res[2] = '0' + (j / 10) % 10;
            res[3] = '0' + (j % 10);

            return;
        }
    }
}


int main(int argc, char *argv[]) {
    if (argc != 4) {
        printf("Usage: %s <file_hashes.txt> <cuda_hashes.txt> <output_file>\n", argv[0]);
        return 1;
    }

    // read from file_hashes.txt
    FILE *f_file = fopen(argv[1], "r");
    if (!f_file) {
        printf("Failed to open %s\n", argv[1]);
        return 1;
    }

    int file_count = 0;
    char buffer[HASH_LEN + 2];
    while (fgets(buffer, sizeof(buffer), f_file)) file_count++;
    rewind(f_file);

    char *h_file_hashes = (char *)malloc(file_count * HASH_LEN);

    for (int i = 0; i < file_count; i++) {
        fgets(buffer, sizeof(buffer), f_file);
        buffer[strcspn(buffer, "\n")] = '\0';
        memcpy(&h_file_hashes[i * HASH_LEN], buffer, HASH_LEN);
    }
    fclose(f_file);

    // read from cuda_hashes.txt
    FILE *f_cuda = fopen(argv[2], "r");
    if (!f_cuda) {
        printf("Failed to open %s\n", argv[2]);
        return 1;
    }

    char *h_cuda_hashes =
        (char *)malloc(TOTAL_CUDA_PASSWORDS * HASH_LEN);

    for (int i = 0; i < TOTAL_CUDA_PASSWORDS; i++) {
        fgets(buffer, sizeof(buffer), f_cuda);
        buffer[strcspn(buffer, "\n")] = '\0';
        memcpy(&h_cuda_hashes[i * HASH_LEN], buffer, HASH_LEN);
    }
    fclose(f_cuda);

    // allocate memory for GPU
    char *d_file_hashes, *d_cuda_hashes, *d_results;
    int *d_flags;

    cudaMalloc(&d_file_hashes, file_count * HASH_LEN);
    cudaMalloc(&d_cuda_hashes, TOTAL_CUDA_PASSWORDS * HASH_LEN);
    cudaMalloc(&d_results, file_count * RAW_LEN);
    cudaMalloc(&d_flags, file_count * sizeof(int));

    cudaMemcpy(d_file_hashes, h_file_hashes,
               file_count * HASH_LEN, cudaMemcpyHostToDevice);

    cudaMemcpy(d_cuda_hashes, h_cuda_hashes,
               TOTAL_CUDA_PASSWORDS * HASH_LEN, cudaMemcpyHostToDevice);

    cudaMemset(d_flags, 0, file_count * sizeof(int));

    int threads = 256;
    int blocks = (file_count + threads - 1) / threads;

    crackKernel<<<blocks, threads>>>(
        d_file_hashes,
        file_count,
        d_cuda_hashes,
        d_results,
        d_flags
    );
    cudaDeviceSynchronize();

    char *h_results = (char *)malloc(file_count * RAW_LEN);
    int *h_flags = (int *)malloc(file_count * sizeof(int));

    cudaMemcpy(h_results, d_results,
               file_count * RAW_LEN, cudaMemcpyDeviceToHost);

    cudaMemcpy(h_flags, d_flags,
               file_count * sizeof(int), cudaMemcpyDeviceToHost);

    FILE *out = fopen(argv[3], "w");
    for (int i = 0; i < file_count; i++) {
        if (h_flags[i]) {
            fprintf(out, "%c%c%c%c\n",
                    h_results[i * RAW_LEN],
                    h_results[i * RAW_LEN + 1],
                    h_results[i * RAW_LEN + 2],
                    h_results[i * RAW_LEN + 3]);
        }
    }
    fclose(out);

    printf("Recovered passwords written to %s\n", argv[3]);

    free(h_file_hashes);
    free(h_cuda_hashes);
    free(h_results);
    free(h_flags);

    cudaFree(d_file_hashes);
    cudaFree(d_cuda_hashes);
    cudaFree(d_results);
    cudaFree(d_flags);

    return 0;
}
