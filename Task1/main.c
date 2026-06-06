#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <ctype.h>

#define MAX_WORDS 5000
#define MAX_LEN 50
#define CHUNK_SIZE 65536

typedef struct {
    char word[MAX_LEN];
    int  count; 
} W;

W words[MAX_WORDS];
int wc = 0;

pthread_mutex_t count_lock;   
pthread_mutex_t slice_lock;  

char *buf = NULL;
long file_size = 0;
long next_pos = 0;

void add_word(const char *w) {
    pthread_mutex_lock(&count_lock);

    // update existing
    for (int i = 0; i < wc; i++) {
        if (strcmp(words[i].word, w) == 0) {
            words[i].count++;
            pthread_mutex_unlock(&count_lock);
            return;
        }
    }

    // insert new
    strcpy(words[wc].word, w);
    words[wc].count = 1;
    wc++;

    pthread_mutex_unlock(&count_lock);
}

// Splitting file into chunks to process
void *run() {
    char w[MAX_LEN];
    int p = 0;

    while (1) {
        long s, e; // start, end

        // grab next chunk
        pthread_mutex_lock(&slice_lock);
        if (next_pos >= file_size) {
            pthread_mutex_unlock(&slice_lock);
            break; 
        }
        s = next_pos;
        long proposed = next_pos + CHUNK_SIZE;
        if (proposed > file_size) proposed = file_size;
        next_pos = proposed;
        pthread_mutex_unlock(&slice_lock);

        e = proposed;

        // stops word splitting
        if (s > 0 && isalnum((unsigned char)buf[s - 1])) {
            while (s < e && isalnum((unsigned char)buf[s])) {
                s++;
            }
        }

        if (e < file_size && e > s && isalnum((unsigned char)buf[e - 1])) {
            while (e < file_size && isalnum((unsigned char)buf[e])) {
                e++;
            }
        }

        // get words from chunck
        for (long i = s; i < e; i++) {
            unsigned char c = (unsigned char)buf[i];
            if (isalnum(c)) {
                if (p < MAX_LEN - 1) {
                    w[p++] = (char)tolower(c);
                }
            } else {
                if (p > 0) {
                    w[p] = '\0';
                    add_word(w);
                    p = 0;
                }
            }
        }
    }

    // end any pending word if the last chunk ended with alnum
    if (p > 0) {
        w[p] = '\0';
        add_word(w);
    }

    return NULL;
}

// sorting by count
int cmp(const void *a, const void *b) {
    const W *x = (const W *)a;
    const W *y = (const W *)b;

    if (y->count != x->count) {
        return y->count - x->count;
    }
    // sorting alphabetically for equal count
    return strcmp(x->word, y->word);
}

int main(int n, char *a[]) {
    if (n != 3) return 0;

    int th = atoi(a[2]);

    FILE *f = fopen(a[1], "r");
    fseek(f, 0, SEEK_END);
    file_size = ftell(f);
    rewind(f);

    buf = malloc(file_size + 1);
    fread(buf, 1, file_size, f);
    buf[file_size] = '\0';
    fclose(f);

    pthread_t t[th];

    pthread_mutex_init(&count_lock, NULL);
    pthread_mutex_init(&slice_lock, NULL);

    next_pos = 0;

    for (int i = 0; i < th; i++) {
        pthread_create(&t[i], NULL, run, NULL);
    }

    for (int i = 0; i < th; i++) {
        pthread_join(t[i], NULL);
    }

    // sorting the result
    qsort(words, wc, sizeof(W), cmp);

    FILE *out = fopen("result.txt", "w");

    for (int i = 0; i < wc; i++) {
        fprintf(out, "%s %d\n", words[i].word, words[i].count);
    }

    fclose(out);

    pthread_mutex_destroy(&count_lock);
    pthread_mutex_destroy(&slice_lock);
    free(buf);

    return 0;
}
