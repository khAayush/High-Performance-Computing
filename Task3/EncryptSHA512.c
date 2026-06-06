#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <crypt.h>
#include <unistd.h>

/******************************************************************************
  This program reads plaintext passwords from a file (one per line),
  encrypts each using SHA-512 with a fixed salt, and writes the hashes
  to an output file named "SHA512encrypted1.txt".

  Compile with:
    cc -o EncryptSHA512 EncryptSHA512.c -lcrypt

  Run with:
    ./EncryptSHA512 input.txt

  Each line in input.txt should contain one plaintext password.
******************************************************************************/

#define SALT "$6$AS$"

int main(int argc, char *argv[]) {

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <input_password_file>\n", argv[0]);
        return 1;
    }

    const char *FileName  = argv[1];

    FILE *fin  = fopen(FileName, "r");
    if (!fin) {
        perror("Error opening input file");
        return 1;
    }

    FILE *fout = fopen("cuda_hashes.txt", "w");
    if (!fout) {
        perror("Error opening output file");
        fclose(fin);
        return 1;
    }

    char line[1024];

    // Read each line (one password per line)
    while (fgets(line, sizeof(line), fin)) {
        // Strip newline characters
        size_t len = strcspn(line, "\r\n");
        line[len] = '\0';

        // Skip empty lines
        if (len == 0) {
            continue;
        }

        // Encrypt using SHA-512 with the fixed SALT
        char *hash = crypt(line, SALT);
        if (hash == NULL) {
            fprintf(stderr, "crypt() failed for password: %s\n", line);
            continue;
        }

        // Write hash to output file
        fprintf(fout, "%s\n", hash);
    }

    fclose(fin);
    fclose(fout);

    printf("Encrypted passwords written to %s\n", FileName);

    return 0;
}
