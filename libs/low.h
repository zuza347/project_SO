#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <pthread.h>
#include <sys/ipc.h>
#include <sys/types.h>
#include <errno.h>

#ifndef FILE_SIZE
#define FILE_SIZE 4096
#endif

#ifndef SUCCESS
#define SUCCESS 0
#endif

#ifndef FAILURE
#define FAILURE (-1)
#endif

// -------------------- Sciezki do procesow w Muzeum --------------------
#define PS_VISITOR_PATH   "build/visitor"
#define PS_VISITOR_NAME   "./build/visitor"

#define PS_CASHIER_PATH   "build/cashier"
#define PS_CASHIER_NAME   "./build/cashier"

#define PS_SECURITY_PATH  "build/security"
#define PS_SECURITY_NAME  "./build/security"

// Sciezka bazowa do ftok
#define KEY_PATH          "."

// -------------------- Generowanie kluczy IPC --------------------
static inline key_t get_key(int id) {
    key_t key = ftok(KEY_PATH, id);
    if (key == FAILURE) {
        perror("ftok-get_key");
        exit(EXIT_FAILURE);
    }
    return key;
}

// -------------------- Zarzadzanie watkami POSIX --------------------
static inline pthread_t new_thread(void* (*thread_func)(void*), void* thread_args) {
    pthread_t tid;
    int status = pthread_create(&tid, NULL, thread_func, thread_args);
    if (status != 0) {
        errno = status;
        perror("pthread_create");
        exit(EXIT_FAILURE);
    }
    return tid;
}

// -------------------- Alokacja pamieci i obsluga plikow --------------------
static inline char* alloc(void) {
    char* result = (char*)malloc(FILE_SIZE * sizeof(char));
    if (result == NULL) {
        perror("alloc");
        exit(EXIT_FAILURE);
    }
    result[0] = '\0';
    return result;
}

static inline char* read_file(const char* filepath, size_t* result_size) {
    int fd = open(filepath, O_RDONLY);
    if (fd == FAILURE) {
        perror("read_file-open");
        return NULL;
    }

    char* result = NULL;
    ssize_t bytes_read;
    size_t curr_size = 0;
    size_t total_bytes = 0;
    char buffer[FILE_SIZE];

    while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0) {
        if (result == NULL) {
            result = alloc();
            curr_size = 1;
        } else {
            curr_size++;
            char* new_res = (char*)realloc(result, FILE_SIZE * curr_size * sizeof(char));
            if (!new_res) {
                free(result);
                if (close(fd) == FAILURE) {
                    perror("read_file-close");
                }
                perror("read_file-realloc");
                return NULL;
            }
            result = new_res;
        }

        memcpy(result + total_bytes, buffer, (size_t)bytes_read);
        total_bytes += (size_t)bytes_read;
    }

    if (bytes_read == FAILURE) {
        perror("read_file-read");
        free(result);
        if (close(fd) == FAILURE) {
            perror("read_file-close");
        }
        return NULL;
    }

    if (result != NULL) {
        char* final_res = (char*)realloc(result, (total_bytes + 1) * sizeof(char));
        if (final_res) result = final_res;
        result[total_bytes] = '\0';
    } else {
        result = alloc();
        result[0] = '\0';
    }

    if (result_size) {
        *result_size = total_bytes;
    }

    if (close(fd) == FAILURE) {
        perror("read_file-close");
    }
    return result;
}

static inline int __write_all(int fd, const char* text, size_t len) {
    size_t written = 0;
    while (written < len) {
        ssize_t n = write(fd, text + written, len - written);
        if (n == FAILURE) {
            if (errno == EINTR) continue;
            perror("write_all");
            return FAILURE;
        }
        written += (size_t)n;
    }
    return SUCCESS;
}

static inline void write_file(const char* filepath, const char* text) {
    int fd = open(filepath, O_CREAT | O_WRONLY | O_TRUNC, 0600);
    if (fd == FAILURE) {
        perror("write_file-open");
        return;
    }
    if (text && text[0] != '\0') {
        __write_all(fd, text, strlen(text));
    }
    if (close(fd) == FAILURE) {
        perror("write_file-close");
    }
}

static inline void append_file(const char* filepath, const char* text) {
    int fd = open(filepath, O_CREAT | O_WRONLY | O_APPEND, 0600);
    if (fd == FAILURE) {
        perror("append_file-open");
        return;
    }
    if (text && text[0] != '\0') {
        __write_all(fd, text, strlen(text));
    }
    if (close(fd) == FAILURE) {
        perror("append_file-close");
    }
}
